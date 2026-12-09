//----------------------------------------------------------------------
// Branch-and-price for the Bin Packing Problem with Conflict Classes.
// See branchandprice.h and Section 10 of the assignment.
//
// Overview
//  * Column pool: every column ever generated is stored once, as the sorted
//    list of ORIGINAL items it contains (a valid bin of the original instance).
//  * Node: the Ryan-Foster decisions of the node, i.e. the pairs "together"
//    (T) and "separated" (D). When a node is processed it is turned into a
//    reduced instance I_N (Lemma 9): the items are the groups (connected
//    components of (I,T)), two groups conflict if some pair of their items is
//    in a common class or in D.
//  * Restricted master LP of a node: one equality per group, one column per
//    singleton group plus every admissible column of the pool. Solved by
//    Gurobi as an LP (the only use of Gurobi inside the B&P itself).
//  * Pricing (knapsack with conflicts over the groups, values u_G, sizes
//    s(G)): first a randomized greedy heuristic; only if it finds no column
//    with negative reduced cost, an exact combinatorial branch-and-bound.
//  * Lower bounds: Farley's bound ceil(z_PMR / max(1, alpha*)) after each exact
//    pricing (alpha* = optimal pricing value); when alpha* <= 1 it is z_LP.
//  * Tree: best-bound first (ties: deepest node first), Ryan-Foster branching
//    on the pair of groups with phi closest to 1/2.
//  * Primal heuristics: a cheap rounding of the LP solution at every node and
//    (optional, Section 10.6) Gurobi MIP over the columns of the pool.
//----------------------------------------------------------------------
#include "branchandprice.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <queue>
#include <random>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

extern "C" {
#include "gurobi_c.h"
}

using namespace std;

namespace {

typedef chrono::steady_clock Clock;

// A column is "improving" if u(B) > 1 + EPS_RC (reduced cost < -EPS_RC).
const double EPS_RC = 1e-6;
// Tolerance used to round lower bounds up: ceil(z - EPS_LB).
const double EPS_LB = 1e-6;
// Tolerance to decide whether an LP value is integral.
const double EPS_INT = 1e-6;

// Maximum number of columns added to the master per pricing round.
const int MAX_COLS_PER_ROUND = 20;

int CeilLB(double z) { return (int)ceil(z - EPS_LB); }

//------------------------------------------------------------------ timer
struct Timer {
  Clock::time_point start;
  double limit;
  double Elapsed() const { return chrono::duration<double>(Clock::now() - start).count(); }
  double Remaining() const { return limit - Elapsed(); }
  bool Out() const { return Remaining() <= 0.0; }
};

//------------------------------------------------------------ column pool
// Each column is a valid bin of the original instance, kept once (sorted
// list of original items).
struct ColumnPool {
  vector<vector<int> > cols;
  map<vector<int>, int> index;

  // Returns the id of the column with these items (inserting it if new).
  int Add(vector<int> items) {
    sort(items.begin(), items.end());
    map<vector<int>, int>::iterator it = index.find(items);
    if (it != index.end()) return it->second;
    int id = (int)cols.size();
    cols.push_back(items);
    index[items] = id;
    return id;
  }
  int Find(vector<int> items) const {
    sort(items.begin(), items.end());
    map<vector<int>, int>::const_iterator it = index.find(items);
    return it == index.end() ? -1 : it->second;
  }
};

//------------------------------------------------------------------- node
struct Node {
  vector<pair<int, int> > together;   // Ryan-Foster pairs "together"
  vector<pair<int, int> > separated;  // Ryan-Foster pairs "separated"
  int lb;                             // proved lower bound for the node
  int depth;
  long long id;
};

struct NodeCmp {   // priority_queue top = smallest lb, then deepest, then newest
  bool operator()(const Node *a, const Node *b) const {
    if (a->lb != b->lb) return a->lb > b->lb;
    if (a->depth != b->depth) return a->depth < b->depth;
    return a->id < b->id;
  }
};

//------------------------------------------------- reduced instance I_N
struct Reduced {
  int r;                                // number of groups
  vector<vector<int> > items;           // items[g] = original items of group g
  vector<long long> gsize;              // s(G)
  vector<int> gof;                      // gof[i] = group of original item i
  vector<vector<char> > conf;           // conf[g][h] = 1 if groups conflict

  // Builds I_N from the decisions of the node. Returns false if some group is
  // invalid (Lemma 9(a)): then the node has no feasible solution.
  bool Build(const BinPackingData &data, const vector<pair<int, int> > &edges,
             const Node &nd) {
    int n = data.n;
    vector<int> parent(n + 1);
    for (int i = 0; i <= n; i++) parent[i] = i;
    auto find = [&](int x) {
      while (parent[x] != x) { parent[x] = parent[parent[x]]; x = parent[x]; }
      return x;
    };
    for (size_t a = 0; a < nd.together.size(); a++) {
      int x = find(nd.together[a].first), y = find(nd.together[a].second);
      if (x != y) parent[x] = y;
    }
    gof.assign(n + 1, -1);
    items.clear();
    gsize.clear();
    vector<int> gid_of_root(n + 1, -1);
    for (int i = 1; i <= n; i++) {
      int x = find(i);
      if (gid_of_root[x] < 0) {
        gid_of_root[x] = (int)items.size();
        items.push_back(vector<int>());
        gsize.push_back(0);
      }
      int g = gid_of_root[x];
      gof[i] = g;
      items[g].push_back(i);
      gsize[g] += data.size[i];
    }
    r = (int)items.size();
    for (int g = 0; g < r; g++)
      if (gsize[g] > data.C) return false;
    conf.assign(r, vector<char>(r, 0));
    for (size_t e = 0; e < edges.size(); e++) {
      int g = gof[edges[e].first], h = gof[edges[e].second];
      if (g == h) return false;            // two conflicting items forced together
      conf[g][h] = conf[h][g] = 1;
    }
    for (size_t a = 0; a < nd.separated.size(); a++) {
      int g = gof[nd.separated[a].first], h = gof[nd.separated[a].second];
      if (g == h) return false;
      conf[g][h] = conf[h][g] = 1;
    }
    return true;
  }

  // Maps a column of original items to a set of groups if it is admissible
  // in this node (contains each group entirely or not at all, and has no two
  // conflicting groups). `cnt` is a work array of size r, all zeros on entry
  // and on exit.
  bool MapColumn(const vector<int> &col, vector<int> &groups, vector<int> &cnt) const {
    groups.clear();
    for (size_t a = 0; a < col.size(); a++) {
      int g = gof[col[a]];
      if (cnt[g]++ == 0) groups.push_back(g);
    }
    bool ok = true;
    for (size_t a = 0; a < groups.size() && ok; a++)
      if (cnt[groups[a]] != (int)items[groups[a]].size()) ok = false;
    for (size_t a = 0; a < groups.size() && ok; a++)
      for (size_t b = a + 1; b < groups.size() && ok; b++)
        if (conf[groups[a]][groups[b]]) ok = false;
    for (size_t a = 0; a < groups.size(); a++) cnt[groups[a]] = 0;
    return ok;
  }

  vector<int> Expand(const vector<int> &groups) const {
    vector<int> col;
    for (size_t a = 0; a < groups.size(); a++)
      col.insert(col.end(), items[groups[a]].begin(), items[groups[a]].end());
    sort(col.begin(), col.end());
    return col;
  }
};

//------------------------------------------------------- master LP (Gurobi)
struct MasterLP {
  GRBmodel *model = nullptr;
  int r = 0;
  vector<vector<int> > colGroups;     // groups of each LP column
  vector<int> colPoolId;              // pool id of each LP column
  unordered_set<int> inLP;            // pool ids already in the LP

  bool Init(GRBenv *env, int nrows) {
    r = nrows;
    if (GRBnewmodel(env, &model, "pmr", 0, NULL, NULL, NULL, NULL, NULL)) return false;
    vector<char> sense(r, GRB_EQUAL);
    vector<double> rhs(r, 1.0);
    if (GRBaddconstrs(model, r, 0, NULL, NULL, NULL, sense.data(), rhs.data(), NULL))
      return false;
    return true;
  }
  ~MasterLP() { if (model) GRBfreemodel(model); }

  // Adds a column (set of groups) if its pool id is not yet in the LP.
  bool AddColumn(const vector<int> &groups, int poolId) {
    if (inLP.count(poolId)) return false;
    inLP.insert(poolId);
    vector<int> ind(groups.begin(), groups.end());
    vector<double> val(groups.size(), 1.0);
    GRBaddvar(model, (int)ind.size(), ind.data(), val.data(), 1.0, 0.0, GRB_INFINITY,
              GRB_CONTINUOUS, NULL);
    colGroups.push_back(groups);
    colPoolId.push_back(poolId);
    return true;
  }

  // Solves the LP. Returns false if not solved to optimality (time limit or
  // numerical trouble).
  bool Solve(double timelimit, double &obj, vector<double> &x, vector<double> &u) {
    if (timelimit <= 0) return false;
    GRBsetdblparam(GRBgetenv(model), "TimeLimit", timelimit);
    if (GRBoptimize(model)) return false;
    int status;
    GRBgetintattr(model, "Status", &status);
    if (status != GRB_OPTIMAL) return false;
    GRBgetdblattr(model, "ObjVal", &obj);
    int nc = (int)colGroups.size();
    x.assign(nc, 0.0);
    u.assign(r, 0.0);
    GRBgetdblattrarray(model, "X", 0, nc, x.data());
    GRBgetdblattrarray(model, "Pi", 0, r, u.data());
    return true;
  }
};

//---------------------------------------------------------------- pricing
// Knapsack with conflicts over the groups of a node: maximize u(B) subject to
// s(B) <= C and no two conflicting groups in B. Groups with u_g <= 0 are
// ignored (removing them never decreases u(B)).
struct PricingColumn {
  double value;
  vector<int> groups;
};

class Pricer {
public:
  Pricer(const Reduced &R, long long C, const vector<double> &u, mt19937_64 &rng)
      : R(R), C(C), u(u), rng(rng) {
    for (int g = 0; g < R.r; g++)
      if (u[g] > 1e-9) cand.push_back(g);
    sort(cand.begin(), cand.end(), [&](int a, int b) {
      double ra = u[a] / R.gsize[a], rb = u[b] / R.gsize[b];
      if (ra != rb) return ra > rb;
      return u[a] > u[b];
    });
  }

  // Heuristic pricing: several greedy constructions (by ratio u/s, by value,
  // forcing each of the best groups as a seed, randomized ratios), each
  // followed by a simple 1-1 swap local search. Returns the distinct columns
  // with u(B) > 1 + EPS_RC (best first), and in bestValue the best value seen.
  vector<PricingColumn> Heuristic(double &bestValue) {
    bestValue = 0.0;
    set<vector<int> > seen;
    vector<PricingColumn> out;
    auto consider = [&](vector<int> groups) {
      LocalSearch(groups);
      double v = Value(groups);
      bestValue = max(bestValue, v);
      if (v > 1.0 + EPS_RC) {
        sort(groups.begin(), groups.end());
        if (seen.insert(groups).second) out.push_back(PricingColumn{v, groups});
      }
    };
    if (cand.empty()) return out;

    consider(Greedy(cand, -1));                       // ratio order
    vector<int> byValue = cand;
    sort(byValue.begin(), byValue.end(), [&](int a, int b) { return u[a] > u[b]; });
    consider(Greedy(byValue, -1));                    // value order
    int nseeds = min((int)cand.size(), 30);
    for (int s = 0; s < nseeds; s++) consider(Greedy(cand, byValue[s]));
    uniform_real_distribution<double> noise(0.7, 1.3);
    for (int rep = 0; rep < 10; rep++) {              // randomized ratios
      vector<pair<double, int> > key;
      for (size_t a = 0; a < cand.size(); a++)
        key.push_back(make_pair(-u[cand[a]] / R.gsize[cand[a]] * noise(rng), cand[a]));
      sort(key.begin(), key.end());
      vector<int> order;
      for (size_t a = 0; a < key.size(); a++) order.push_back(key[a].second);
      consider(Greedy(order, -1));
    }
    sort(out.begin(), out.end(),
         [](const PricingColumn &a, const PricingColumn &b) { return a.value > b.value; });
    if ((int)out.size() > MAX_COLS_PER_ROUND) out.resize(MAX_COLS_PER_ROUND);
    return out;
  }

  // Exact pricing: depth-first branch-and-bound on the candidate groups
  // (sorted by u/s), with the fractional-knapsack (Dantzig) bound computed
  // over the groups still compatible with the current partial bin.
  // Returns false if the time ran out (then nothing is certified). On
  // success, alphaStar = max(1, max_B u(B)) (exact) and `found` holds
  // improving columns met during the search (the optimal one included).
  bool Exact(const Timer &timer, double &alphaStar, vector<PricingColumn> &found) {
    found.clear();
    m = (int)cand.size();
    w.assign(m, 0); v.assign(m, 0.0);
    for (int a = 0; a < m; a++) { w[a] = R.gsize[cand[a]]; v[a] = u[cand[a]]; }
    adj.assign(m, vector<int>());
    for (int a = 0; a < m; a++)
      for (int b = a + 1; b < m; b++)
        if (R.conf[cand[a]][cand[b]]) adj[a].push_back(b);
    blocked.assign(m, 0);
    cur.clear();
    // Only values above 1 matter: below 1 there is no improving column and
    // Farley's alpha is max(1, alpha*) anyway.
    best = 1.0;
    bestSet.clear();
    improving.clear();
    nodes = 0;
    aborted = false;
    tm = &timer;
    Rec(0, 0, 0.0);
    if (aborted) return false;
    alphaStar = best;
    // The optimal column and the other improving columns found on the way.
    set<vector<int> > seen;
    auto push = [&](const vector<int> &pos) {
      vector<int> groups;
      for (size_t a = 0; a < pos.size(); a++) groups.push_back(cand[pos[a]]);
      LocalSearch(groups);
      double val = Value(groups);
      sort(groups.begin(), groups.end());
      if (val > 1.0 + EPS_RC && seen.insert(groups).second)
        found.push_back(PricingColumn{val, groups});
    };
    if (!bestSet.empty()) push(bestSet);
    for (int a = (int)improving.size() - 1; a >= 0 && (int)found.size() < MAX_COLS_PER_ROUND; a--)
      push(improving[a]);
    return true;
  }

private:
  const Reduced &R;
  long long C;
  const vector<double> &u;
  mt19937_64 &rng;
  vector<int> cand;

  // exact search state
  int m = 0;
  vector<long long> w;
  vector<double> v;
  vector<vector<int> > adj;
  vector<int> blocked, cur, bestSet;
  vector<vector<int> > improving;
  double best = 0;
  long long nodes = 0;
  bool aborted = false;
  const Timer *tm = nullptr;

  double Value(const vector<int> &groups) const {
    double s = 0;
    for (size_t a = 0; a < groups.size(); a++) s += u[groups[a]];
    return s;
  }
  bool Compatible(const vector<int> &groups, int g, long long load) const {
    if (load + R.gsize[g] > C) return false;
    for (size_t a = 0; a < groups.size(); a++)
      if (R.conf[groups[a]][g]) return false;
    return true;
  }
  // Greedy: optionally starts with `seed`, then scans `order`.
  vector<int> Greedy(const vector<int> &order, int seed) const {
    vector<int> groups;
    long long load = 0;
    if (seed >= 0) { groups.push_back(seed); load = R.gsize[seed]; }
    for (size_t a = 0; a < order.size(); a++) {
      int g = order[a];
      if (g == seed) continue;
      if (Compatible(groups, g, load)) { groups.push_back(g); load += R.gsize[g]; }
    }
    return groups;
  }
  // 1-1 swaps (and insertions) while the value improves.
  void LocalSearch(vector<int> &groups) const {
    bool improved = true;
    int guard = 0;
    while (improved && guard++ < 50) {
      improved = false;
      long long load = 0;
      vector<char> in(R.r, 0);
      for (size_t a = 0; a < groups.size(); a++) { load += R.gsize[groups[a]]; in[groups[a]] = 1; }
      for (size_t c = 0; c < cand.size() && !improved; c++) {
        int g = cand[c];
        if (in[g]) continue;
        if (Compatible(groups, g, load)) { groups.push_back(g); improved = true; break; }
        for (size_t a = 0; a < groups.size() && !improved; a++) {
          int h = groups[a];
          if (u[g] <= u[h] + 1e-12) continue;
          vector<int> rest = groups;
          rest.erase(rest.begin() + a);
          if (Compatible(rest, g, load - R.gsize[h])) {
            rest.push_back(g);
            groups = rest;
            improved = true;
          }
        }
      }
    }
  }
  void Rec(int pos, long long load, double val) {
    if (aborted) return;
    if ((++nodes & 4095) == 0 && tm->Out()) { aborted = true; return; }
    if (val > best + 1e-12) {
      best = val;
      bestSet = cur;
      if (val > 1.0 + EPS_RC) improving.push_back(cur);
    }
    // Dantzig bound over the remaining compatible groups
    double bound = val;
    long long cap = C - load;
    for (int q = pos; q < m; q++) {
      if (blocked[q]) continue;
      if (w[q] <= cap) { cap -= w[q]; bound += v[q]; }
      else { bound += v[q] * (double)cap / (double)w[q]; break; }
    }
    if (bound <= best + 1e-12) return;
    for (int q = pos; q < m; q++) {
      if (blocked[q] || load + w[q] > C) continue;
      // branch: take q (as the next item of the bin); items pos..q-1 are skipped
      cur.push_back(q);
      for (size_t a = 0; a < adj[q].size(); a++) blocked[adj[q][a]]++;
      Rec(q + 1, load + w[q], val + v[q]);
      for (size_t a = 0; a < adj[q].size(); a++) blocked[adj[q][a]]--;
      cur.pop_back();
      if (aborted) return;
      // bound for the subtree where q (and everything before it) is skipped
      double b2 = val;
      long long cap2 = C - load;
      for (int p = q + 1; p < m; p++) {
        if (blocked[p]) continue;
        if (w[p] <= cap2) { cap2 -= w[p]; b2 += v[p]; }
        else { b2 += v[p] * (double)cap2 / (double)w[p]; break; }
      }
      if (b2 <= best + 1e-12) return;
    }
  }
};

//--------------------------------------------------------------- solver
class BPSolver {
public:
  BPSolver(BinPackingData &data, const Timer &timer)
      : data(data), timer(timer), rng(data.seed) {}

  ~BPSolver() { if (env) GRBfreeenv(env); }

  void Run();

private:
  BinPackingData &data;
  Timer timer;
  mt19937_64 rng;
  GRBenv *env = nullptr;
  vector<pair<int, int> > edges;      // conflict graph of the original instance
  ColumnPool pool;
  long long nodeCounter = 0, nodesProcessed = 0;
  size_t poolSizeAtLastMIP = 0;
  double lastLog = -1.0;
  // Only for testing the tree: BP_SEM_HEURISTICAS=1 disables the LP rounding
  // and the MIP heuristic (the incumbent then comes only from integral LPs).
  bool useHeuristics = getenv("BP_SEM_HEURISTICAS") == nullptr;

  enum Status { PRUNED, BRANCHED, TIMEOUT };

  void BuildConflictEdges();
  bool TryUpdate(const vector<vector<int> > &bins, const char *who);
  Status ProcessNode(Node *nd, vector<Node *> &children);
  void RoundingHeuristic(const Reduced &R, const MasterLP &lp, const vector<double> &x);
  void MIPHeuristic(double maxTime);
};

void BPSolver::BuildConflictEdges() {
  set<pair<int, int> > s;
  for (int t = 0; t < data.k; t++) {
    const vector<int> &c = data.cls[t];
    for (size_t a = 0; a < c.size(); a++)
      for (size_t b = a + 1; b < c.size(); b++)
        s.insert(make_pair(min(c[a], c[b]), max(c[a], c[b])));
  }
  edges.assign(s.begin(), s.end());
}

bool BPSolver::TryUpdate(const vector<vector<int> > &bins, const char *who) {
  if ((int)bins.size() >= data.best_value) return false;
  string msg;
  if (!data.CheckSolution(bins, msg)) {
    cout << "[B&P] warning: infeasible solution from " << who << ": " << msg << endl;
    return false;
  }
  data.UpdateBest(bins);
  for (size_t b = 0; b < bins.size(); b++) pool.Add(bins[b]);
  cout << "[B&P] " << timer.Elapsed() << "s: new incumbent " << data.best_value
       << " bins (" << who << ")" << endl;
  return true;
}

// Cheap rounding: takes the LP columns in decreasing order of x while they
// are disjoint, then packs the remaining groups by First Fit Decreasing
// (respecting capacity and the conflicts of the node).
void BPSolver::RoundingHeuristic(const Reduced &R, const MasterLP &lp,
                                 const vector<double> &x) {
  vector<int> order;
  for (size_t c = 0; c < x.size(); c++)
    if (x[c] > 1e-6) order.push_back((int)c);
  sort(order.begin(), order.end(), [&](int a, int b) { return x[a] > x[b]; });
  vector<char> used(R.r, 0);
  vector<vector<int> > bins;          // in groups
  vector<long long> load;
  for (size_t a = 0; a < order.size(); a++) {
    const vector<int> &g = lp.colGroups[order[a]];
    bool ok = true;
    for (size_t b = 0; b < g.size() && ok; b++) if (used[g[b]]) ok = false;
    if (!ok) continue;
    long long l = 0;
    for (size_t b = 0; b < g.size(); b++) { used[g[b]] = 1; l += R.gsize[g[b]]; }
    bins.push_back(g);
    load.push_back(l);
  }
  vector<int> rest;
  for (int g = 0; g < R.r; g++) if (!used[g]) rest.push_back(g);
  sort(rest.begin(), rest.end(), [&](int a, int b) { return R.gsize[a] > R.gsize[b]; });
  for (size_t a = 0; a < rest.size(); a++) {
    int g = rest[a], chosen = -1;
    for (size_t b = 0; b < bins.size() && chosen < 0; b++) {
      if (load[b] + R.gsize[g] > data.C) continue;
      bool ok = true;
      for (size_t c = 0; c < bins[b].size() && ok; c++) if (R.conf[bins[b][c]][g]) ok = false;
      if (ok) chosen = (int)b;
    }
    if (chosen < 0) { chosen = (int)bins.size(); bins.push_back(vector<int>()); load.push_back(0); }
    bins[chosen].push_back(g);
    load[chosen] += R.gsize[g];
  }
  if ((int)bins.size() >= data.best_value) return;
  vector<vector<int> > sol;
  for (size_t b = 0; b < bins.size(); b++) sol.push_back(R.Expand(bins[b]));
  TryUpdate(sol, "LP rounding");
}

// Optional heuristic of Section 10.6: Gurobi solves the integer problem (M)
// restricted to all the columns of the pool (all of them are valid bins of
// the original instance), with a small time limit. Used only as an upper bound.
void BPSolver::MIPHeuristic(double maxTime) {
  double tl = min(maxTime, timer.Remaining());
  if (tl < 0.05) return;
  poolSizeAtLastMIP = pool.cols.size();
  int n = data.n, nc = (int)pool.cols.size();
  GRBmodel *model = nullptr;
  if (GRBnewmodel(env, &model, "mip", 0, NULL, NULL, NULL, NULL, NULL)) return;
  vector<char> sense(n, GRB_EQUAL);
  vector<double> rhs(n, 1.0);
  GRBaddconstrs(model, n, 0, NULL, NULL, NULL, sense.data(), rhs.data(), NULL);
  for (int c = 0; c < nc; c++) {
    vector<int> ind;
    for (size_t a = 0; a < pool.cols[c].size(); a++) ind.push_back(pool.cols[c][a] - 1);
    vector<double> val(ind.size(), 1.0);
    GRBaddvar(model, (int)ind.size(), ind.data(), val.data(), 1.0, 0.0, 1.0, GRB_BINARY, NULL);
  }
  GRBupdatemodel(model);
  // MIP start: the incumbent (its bins are in the pool)
  for (size_t b = 0; b < data.best_solution.size(); b++) {
    int id = pool.Find(data.best_solution[b]);
    if (id >= 0) GRBsetdblattrelement(model, "Start", id, 1.0);
  }
  GRBenv *menv = GRBgetenv(model);
  GRBsetdblparam(menv, "TimeLimit", tl);
  GRBsetintparam(menv, "Threads", 0);
  GRBsetdblparam(menv, "BestObjStop", (double)data.lower_bound);
  GRBsetdblparam(menv, "Cutoff", data.best_value - 0.5);
  GRBoptimize(model);
  int solcount = 0;
  GRBgetintattr(model, "SolCount", &solcount);
  if (solcount > 0) {
    vector<double> x(nc);
    GRBgetdblattrarray(model, "X", 0, nc, x.data());
    vector<vector<int> > bins;
    for (int c = 0; c < nc; c++)
      if (x[c] > 0.5) bins.push_back(pool.cols[c]);
    TryUpdate(bins, "MIP over pool columns");
  }
  GRBfreemodel(model);
}

BPSolver::Status BPSolver::ProcessNode(Node *nd, vector<Node *> &children) {
  Reduced R;
  if (!R.Build(data, edges, *nd)) return PRUNED;          // Lemma 9(a)

  MasterLP lp;
  if (!lp.Init(env, R.r)) { cout << "[B&P] Gurobi error creating the LP" << endl; return TIMEOUT; }
  // initial columns: singleton groups (always admissible: master always feasible)
  for (int g = 0; g < R.r; g++) lp.AddColumn(vector<int>(1, g), pool.Add(R.items[g]));
  // admissible columns of the pool
  vector<int> cnt(R.r, 0), groups;
  for (int c = 0; c < (int)pool.cols.size(); c++)
    if (R.MapColumn(pool.cols[c], groups, cnt)) lp.AddColumn(groups, c);

  double z = 0;
  vector<double> x, u;
  bool timedOut = false, forceExact = false;
  while (true) {
    if (timer.Out()) { timedOut = true; break; }
    if (!lp.Solve(timer.Remaining(), z, x, u)) { timedOut = true; break; }

    Pricer pricer(R, data.C, u, rng);
    double heurBest;
    vector<PricingColumn> cols;
    if (!forceExact) cols = pricer.Heuristic(heurBest);
    bool exact = false;
    double alpha = 1.0;
    if (cols.empty()) {
      // Only now (the heuristic found no improving column) the exact pricing
      // is called. Column generation ends only when it certifies that there
      // is no column with negative reduced cost (Section 10.7(b)).
      exact = true;
      forceExact = false;
      if (!pricer.Exact(timer, alpha, cols)) { timedOut = true; break; }
      // Farley's bound (Lemma 6(b)); with alpha = 1 it is z_LP (Lemma 6(c)).
      int farley = CeilLB(z / alpha);
      if (farley > nd->lb) nd->lb = farley;
      if (nd->lb >= data.best_value) return PRUNED;
    }
    int added = 0;
    for (size_t a = 0; a < cols.size(); a++)
      if (lp.AddColumn(cols[a].groups, pool.Add(R.Expand(cols[a].groups)))) added++;
    if (added == 0) {
      // heuristic columns were all already in the LP (numerical tolerance):
      // go to the exact pricing in the next round
      if (!exact) { forceExact = true; continue; }
      break;                         // column generation converged
    }
  }

  // Periodic log
  if (timer.Elapsed() - lastLog >= 1.0 || nodesProcessed == 0) {
    lastLog = timer.Elapsed();
    cout << "[B&P] " << lastLog << "s: node " << nd->id << " depth " << nd->depth
         << " groups " << R.r << " LP " << z << " node lb " << nd->lb
         << " | incumbent " << data.best_value << " | pool " << pool.cols.size()
         << " cols" << endl;
  }

  if (timedOut) return TIMEOUT;
  if (nd->lb >= data.best_value) return PRUNED;

  // integral LP solution: optimal for the node
  bool integral = true;
  for (size_t c = 0; c < x.size() && integral; c++)
    if (x[c] > EPS_INT && x[c] < 1.0 - EPS_INT) integral = false;
  if (integral) {
    vector<vector<int> > sol;
    for (size_t c = 0; c < x.size(); c++)
      if (x[c] > 0.5) sol.push_back(pool.cols[lp.colPoolId[c]]);
    TryUpdate(sol, "integral LP");
    return PRUNED;
  }

  if (useHeuristics) RoundingHeuristic(R, lp, x);
  if (nd->lb >= data.best_value) return PRUNED;

  // Ryan-Foster: pair of groups with phi closest to 1/2 (Proposition 7)
  unordered_map<long long, double> phi;
  for (size_t c = 0; c < x.size(); c++) {
    if (x[c] <= EPS_INT) continue;
    const vector<int> &g = lp.colGroups[c];
    for (size_t a = 0; a < g.size(); a++)
      for (size_t b = a + 1; b < g.size(); b++) {
        int p = min(g[a], g[b]), q = max(g[a], g[b]);
        phi[(long long)p * R.r + q] += x[c];
      }
  }
  int bp = -1, bq = -1;
  double bestDist = 2.0;
  for (unordered_map<long long, double>::iterator it = phi.begin(); it != phi.end(); ++it) {
    double f = it->second;
    if (f <= EPS_INT || f >= 1.0 - EPS_INT) continue;
    int p = (int)(it->first / R.r), q = (int)(it->first % R.r);
    double d = fabs(f - 0.5);
    // ties: prefer the pair with larger total size (more decisive)
    if (d < bestDist - 1e-9 ||
        (d < bestDist + 1e-9 && bp >= 0 &&
         R.gsize[p] + R.gsize[q] > R.gsize[bp] + R.gsize[bq])) {
      bestDist = d; bp = p; bq = q;
    }
  }
  if (bp < 0) {
    // Should not happen (Proposition 7); be safe and do not lose the node.
    cout << "[B&P] warning: fractional solution without fractional pair" << endl;
    return TIMEOUT;
  }
  int i = R.items[bp][0], j = R.items[bq][0];

  // child "separated"
  Node *b = new Node(*nd);
  b->separated.push_back(make_pair(i, j));
  b->depth = nd->depth + 1;
  b->id = ++nodeCounter;
  children.push_back(b);
  // child "together" (only if the merged group is valid: Lemma 9(a)). It is
  // created last, so it has the larger id and, among nodes with the same
  // bound and depth, is explored first: the dive shrinks the instance.
  if (R.gsize[bp] + R.gsize[bq] <= data.C && !R.conf[bp][bq]) {
    Node *a = new Node(*nd);
    a->together.push_back(make_pair(i, j));
    a->depth = nd->depth + 1;
    a->id = ++nodeCounter;
    children.push_back(a);
  }
  return BRANCHED;
}

void BPSolver::Run() {
  if (data.best_value <= data.lower_bound) return;   // heuristic already optimal

  if (GRBemptyenv(&env) || GRBsetintparam(env, "OutputFlag", 0) ||
      GRBsetintparam(env, "Threads", 1) || GRBstartenv(env)) {
    cout << "[B&P] could not start Gurobi: " << (env ? GRBgeterrormsg(env) : "") << endl;
    return;
  }
  GRBsetintparam(env, "Seed", (int)(data.seed % 1000000));

  BuildConflictEdges();
  // initial columns: {i} for every item and the bins of the incumbent
  for (int i = 1; i <= data.n; i++) pool.Add(vector<int>(1, i));
  for (size_t b = 0; b < data.best_solution.size(); b++) pool.Add(data.best_solution[b]);

  priority_queue<Node *, vector<Node *>, NodeCmp> open;
  Node *root = new Node();
  root->lb = data.lower_bound;
  root->depth = 0;
  root->id = ++nodeCounter;
  open.push(root);

  bool timedOut = false;
  int rootLB = -1;
  while (!open.empty()) {
    if (timer.Out()) { timedOut = true; break; }
    Node *nd = open.top();
    if (nd->lb >= data.best_value) {            // best-first: all others too
      while (!open.empty()) { delete open.top(); open.pop(); }
      break;
    }
    open.pop();
    vector<Node *> children;
    Status st = ProcessNode(nd, children);
    nodesProcessed++;
    if (nd->id == 1) {
      rootLB = nd->lb;
      if (st != TIMEOUT)
        cout << "[B&P] root lower bound " << rootLB << ", incumbent " << data.best_value << endl;
    }
    if (st == TIMEOUT) { open.push(nd); timedOut = true; break; }
    delete nd;
    for (size_t c = 0; c < children.size(); c++) open.push(children[c]);

    // global lower bound = smallest bound among open nodes
    int glb = open.empty() ? data.best_value : min(open.top()->lb, data.best_value);
    if (glb > data.lower_bound) data.lower_bound = glb;

    // optional MIP heuristic over the pool: after the root and then whenever
    // the pool has grown significantly
    if (useHeuristics && data.best_value > data.lower_bound && !open.empty() &&
        (nodesProcessed == 1 ||
         (nodesProcessed % 200 == 0 && pool.cols.size() > poolSizeAtLastMIP * 11 / 10)))
      MIPHeuristic(max(1.0, 0.05 * timer.limit));
  }

  if (!timedOut && open.empty()) {
    data.lower_bound = data.best_value;        // tree exhausted: optimal
  } else {
    int glb = open.empty() ? data.best_value : min(open.top()->lb, data.best_value);
    data.lower_bound = max(data.lower_bound, glb);
  }
  while (!open.empty()) { delete open.top(); open.pop(); }
  cout << "[B&P] " << (timedOut ? "time limit reached" : "tree exhausted") << " after "
       << nodesProcessed << " nodes, " << timer.Elapsed() << "s; best " << data.best_value
       << ", lower bound " << data.lower_bound << ", pool " << pool.cols.size() << " cols"
       << endl;
}

}  // namespace

void BranchAndPrice(BinPackingData &data, double time_limit,
                    const chrono::steady_clock::time_point &start) {
  Timer timer;
  timer.start = start;
  timer.limit = time_limit;
  BPSolver solver(data, timer);
  solver.Run();
}
