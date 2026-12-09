//----------------------------------------------------------------------
// Example of an exact program to solve the Minimum Traveling
// Salesman Problem, using LEMON Library and Integer Linear Programming
// with GUROBI Solver.
//
// This program finds a minimum Traveling Salesman Tour (TSP) via a branch
// and cut approach. The formulation used is given in the page 100 of the
// slides in the link (in portuguese)
//
// http://www.ic.unicamp.br/~fkm/lectures/proglin.pdf
//
// To obtain the cuts that are violated, it uses the Gomory-Hu subroutine, 
// available from LEMON package. For a short explanation why it is interesting
// to use Gomory-Hu tree, see pages 141-142 of the above slides (in portuguese).
//
// OBS.: The edge costs in the graphs available in the same directory do not have the
// same costs computed by TSPLIB
//
// There is a very sofisticated branch and cut program (with source code in C) that 
// obtained exact solutions for graphs with 85,900 cities. For more details, see
// the Concorde TSP Solver at http://www.math.uwaterloo.ca/tsp/concorde.html
// and the book
// [1] William J. Cook, In Pursuit of the Traveling Salesman
//     Mathematics at the Limits of Computation, Princeton University Press, 2014.
// [2] Implementing the Dantzig-Fulkerson-Johnson algorithm for large traveling
// salesman problems. Mathematical Programming, 2003, Volume 97, Issue 1-2, pp 91-153.
//
// Send comments/corrections to Flavio K. Miyazawa.
//----------------------------------------------------------------------
#include <assert.h>
#include <gurobi_c++.h>
#include <float.h>
#include <math.h>
#include <set>
#include <lemon/list_graph.h>
#include <lemon/unionfind.h>
#include <lemon/gomory_hu.h>
#include <lemon/adaptors.h>
#include <lemon/connectivity.h>
#include "mygraphlib.h"
#include "myutils.h"
#include "solver.h"

// This is the type used to obtain the pointer to the problem data. This pointer
// is stored in the branch and cut tree. And when we define separation routines,
// we can recover the pointer and access the problem data again.
class TSP_Data {
public:
  TSP_Data(Graph &graph,
	   NodeStringMap &nodename,
	   NodePosMap &posicaox,
	   NodePosMap &posy,
	   EdgeValueMap &eweight);
  Graph &g;
  int NNodes,NEdges;
  int max_perturb2opt_it; // maximum number of iterations for heuristic Perturb2OPT
  NodeStringMap &vname;
  EdgeStringMap ename;
  NodeColorMap vcolor;
  EdgeColorMap ecolor;
  EdgeValueMap &weight;
  NodePosMap &posx;
  NodePosMap &posy;
  AdjacencyMatrix AdjMat; // adjacency matrix
  vector<Node> BestCircuit; // vector containing the best circuit found
  double BestCircuitValue;
  bool heuristic_two_comb;
  bool two_comb;
  // ------------------------------------------------------------------------------
  // Throttles on how often the *exact* comb/2-matching separation is called (the
  // heuristic one is cheap and is always tried when enabled). All three are
  // independent and combinable; see ExactCombEligible() in separation_routines.
  int comb_every_k_nodes;      // only call it on B&B nodes whose explored-count is a
                                // multiple of this (>=1; 1 means "every eligible node")
  long long comb_node_budget;  // only call it while the explored node count is <= this
                                // (<0 means unlimited). Gurobi's callback API does not
                                // expose the true B&B tree depth, so the node count is
                                // used here as an approximation of search depth.
  bool comb_tailing_off;       // once the best bound stalls for a while, stop calling it
                                // for the remainder of the search (tailing-off detection)
  // tailing-off runtime state (not set from the command line)
  double comb_tailoff_last_bound;
  bool   comb_tailoff_last_bound_set;
  int    comb_tailoff_stall_count;
  bool   comb_tailoff_triggered;
};

TSP_Data::TSP_Data(Graph &graph,NodeStringMap &nodename,
	   NodePosMap &posicaox,NodePosMap &posicaoy,EdgeValueMap &eweight):
           g(graph),vname(nodename),ename(graph),vcolor(graph),ecolor(graph),
	   weight(eweight),posx(posicaox),posy(posicaoy),
	   AdjMat(graph,eweight,MY_INF),BestCircuit(countEdges(graph)) {
  NNodes=countNodes(this->g);  NEdges=countEdges(this->g);
  BestCircuitValue = DBL_MAX;  max_perturb2opt_it = 100;
  heuristic_two_comb=true; two_comb=true;
  comb_every_k_nodes = 1;   comb_node_budget = -1;   comb_tailing_off = false;
  comb_tailoff_last_bound = 0.0;   comb_tailoff_last_bound_set = false;
  comb_tailoff_stall_count = 0;    comb_tailoff_triggered = false;
}


bool Heuristic_2_OPT(AdjacencyMatrix &A,vector<Node> &Circuit,double &BestCircuitValue, int &NNodesCircuit)
{
  double CurrentWeight=0.0,Remove,Insert;
  bool globalimproved,improved;
  vector<Node> CircuitAux(NNodesCircuit);
  int i,j,k,l;
  for (int i=0;i<NNodesCircuit-1;i++) CurrentWeight += A.Cost(Circuit[i],Circuit[i+1]);
  CurrentWeight += A.Cost(Circuit[NNodesCircuit-1],Circuit[0]);

  i=0;   globalimproved = false;
  do { int i1,i2,j1,j2;
    improved=false;
    i1 = i;
    do {
      // one edge is (i1 , i1+1)
      i2 = (i1+1)%NNodesCircuit;
      for (j=2;j<NNodesCircuit-1;j++) {
	j1 = (i1+j)%NNodesCircuit;
	j2 = (j1+1)%NNodesCircuit;
	Remove = A.Cost(Circuit[i1],Circuit[i2])+A.Cost(Circuit[j1],Circuit[j2]);
	Insert = A.Cost(Circuit[i1],Circuit[j1])+A.Cost(Circuit[i2],Circuit[j2]);
	if (Remove-Insert > 0) {
	  k = 0;
	  CircuitAux[k++] = Circuit[i1];
	  for (l=j1;l!=i1;l=(l-1+NNodesCircuit)%NNodesCircuit)
	    CircuitAux[k++] = Circuit[l];
	  for (l=j2;l!=i1;l=(l+1)%NNodesCircuit)
	    CircuitAux[k++] = Circuit[l];

	  for (k=0;k<NNodesCircuit;k++) Circuit[k] = CircuitAux[k];
	  CurrentWeight = CurrentWeight - Remove + Insert;
	  if (CurrentWeight < BestCircuitValue-MY_EPS) {
	    BestCircuitValue = CurrentWeight;
	    globalimproved = true; }
	  improved = true; } }
      i1=(i1+1)%NNodesCircuit;
    } while (i1!=i);
    i = (i+1)%NNodesCircuit;
  }while (improved);
  if (globalimproved) cout << "[Heuristic: 2OPT] New Solution of value " << BestCircuitValue << "\n";
  return(globalimproved);
}

// This routine must be called when the vector x (indexed on the edges) is integer.
// The contained circuit is transformed into a circuit represented by a sequence of nodes.
// The vector x must represent a circuit (must be conected)
bool Update_Circuit(TSP_Data &tsp, Graph::EdgeMap<GRBVar>& x)
{
  NodeNodeMap Adj1(tsp.g), Adj2(tsp.g);
  double CircuitValue;
  Node FirstNode=INVALID,u,ant;
  int n,i,NNodesCircuit;
  
  NNodesCircuit=0; // used to count nodes, only to verify correctness
  // Adj1[v] and Adj2[v] have the two adjacent nodes of v in the circuit
  for (NodeIt v(tsp.g); v != INVALID; ++v) { Adj1[v]=INVALID; Adj2[v]=INVALID; }
  CircuitValue = 0.0;
  for (EdgeIt e(tsp.g); e != INVALID; ++e) { 
    //if (x[e].get(GRB_DoubleAttr_X)>0.1) {
    //  cout << "Aresta " << tsp.vname[tsp.g.v(e)] << " , " << tsp.vname[tsp.g.u(e)] << ": " << x[e].get(GRB_DoubleAttr_X) << "\n";
    //}
    assert(!(NonBinary(x[e].get(GRB_DoubleAttr_X))));
    if (BinaryIsOne(x[e].get(GRB_DoubleAttr_X))) {  // if the edge is in the solution
      Node u,v;
      NNodesCircuit++;
      u = (tsp.g.u(e)); v = (tsp.g.v(e));   // then, obtain the edge nodes u and v
      CircuitValue += tsp.weight[e];
      assert((Adj1[u]==INVALID)||(Adj2[u]==INVALID));
      assert((Adj1[v]==INVALID)||(Adj2[v]==INVALID));  // and say that
      if (Adj1[u]==INVALID) Adj1[u] = v; else Adj2[u] = v; // v is adjacent to u
      if (Adj1[v]==INVALID) Adj1[v] = u; else Adj2[v] = u; } } // and u is adj. to v

  if (CircuitValue > tsp.BestCircuitValue-MY_EPS) return(false);
  // First verify if the circuit is valid
  assert (NNodesCircuit==tsp.NNodes);
  for (NodeIt v(tsp.g);v!=INVALID;++v) assert((Adj1[v]!=INVALID)&&(Adj2[v]!=INVALID));

  // find one node of the circuit
  for (NodeIt v(tsp.g); v != INVALID; ++v) {FirstNode = v; break;}
  
  n = 1;     ant = FirstNode;     u = Adj1[FirstNode];
  // verify if each node have two adjacent nodes
  while (u!=FirstNode) {
    assert(u!=INVALID);
    if (Adj1[u]==ant) {ant = u; u=Adj2[u];}
    else {assert(Adj2[u]==ant); ant=u; u=Adj1[u]; }
    n++;  }
  if (n!=tsp.NNodes) cout << "Solution is not connected" << endl;
  assert(n==tsp.NNodes); 

  // the circuit is ok. So, update the best circuit (remember that at this point
  tsp.BestCircuitValue = CircuitValue; // the new circuit is better than the 
  i = 1;                               // previous best circuit
  tsp.BestCircuit[0] = FirstNode;
  u = Adj2[FirstNode];
  ant = FirstNode;
  while (u!=FirstNode) {
    tsp.BestCircuit[i] = u;      i++;
    if (Adj1[u]==ant) {ant=u; u=Adj2[u];}
    else {ant=u; u=Adj1[u];}    }
  Heuristic_2_OPT(tsp.AdjMat,tsp.BestCircuit,tsp.BestCircuitValue,tsp.NNodes);
  return(true);
}

// ./bin/ex_tsp.e instances/k_d493.gr -mipstart 1 -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 0 -hcomb 1
// Explored 486 nodes (28021 simplex iterations) in 34.82 seconds (47.43 work units)

// ./bin/ex_tsp.e instances/k_d493.gr -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 0 -hcomb 0
// Explored 941 nodes (28419 simplex iterations) in 36.17 seconds (47.77 work units)

// ./bin/ex_tsp.e instances/k_d493.gr -mipfocus 1 -heuristics 0.3 -norelheurtime 10 -comb 0 -hcomb 0
// Explored 1363 nodes (30598 simplex iterations) in 36.82 seconds (48.01 work units)

// ./bin/ex_tsp.e instances/k_d493.gr -mipstart 1 -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 1 -hcomb 1
// Explored 346 nodes (26944 simplex iterations) in 41.06 seconds (47.48 work units)

// ./bin/ex_tsp.e instances/k_d493.gr -mipstart 1 -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 1 -hcomb 0
// Explored 132 nodes (24888 simplex iterations) in 43.30 seconds (48.61 work units)


// Tailing-off detection parameters for the exact comb separation throttle: after
// COMB_TAILOFF_PATIENCE consecutive eligibility checks where the best bound (OBJBND)
// improved by less than COMB_TAILOFF_REL_EPS in relative terms, the search is
// considered to have "tailed off" with respect to this cut family, and exact comb
// separation is disabled for the remainder of the run (it stopped paying for its cost).
static const int COMB_TAILOFF_PATIENCE = 50;
static const double COMB_TAILOFF_REL_EPS = 1e-3;

class separation_routines: public GRBCallback
{ TSP_Data &tsp;
  Graph::EdgeMap<GRBVar>& x;
  double (GRBCallback::*solution_value)(GRBVar);
public:
  separation_routines(TSP_Data &tsp, Graph::EdgeMap<GRBVar>& x) : tsp(tsp),x(x)  {    }
protected:

  // ------------------------------------------------------------------------------------
  // Decides whether the (expensive) exact comb/2-matching separation should run at the
  // current callback invocation. Combines three independent throttles -- every-K-nodes,
  // a node budget standing in for depth, and tailing-off -- ALL of the enabled ones must
  // pass for this to return true. Called only from callback(), so `where` is valid.
  bool ExactCombEligible()
  {
    double nodecnt = (where==GRB_CB_MIPSOL) ? getDoubleInfo(GRB_CB_MIPSOL_NODCNT)
                                             : getDoubleInfo(GRB_CB_MIPNODE_NODCNT);

    // 1. Every K nodes: skip unless the explored-node count is a multiple of K.
    if (tsp.comb_every_k_nodes > 1) {
      long long n = (long long)(nodecnt + 0.5);
      if (n % tsp.comb_every_k_nodes != 0) return false;
    }

    // 2. Node budget (approximates "only up to a certain depth"): skip once the
    // explored node count exceeds the budget. Gurobi's callback API has no attribute
    // for the true B&B tree depth, so the node count is used as a proxy for how far
    // the search has progressed.
    // Testing the removal of this test
    //if (tsp.comb_node_budget >= 0 && nodecnt > (double)tsp.comb_node_budget) return false;

    // 3. Tailing-off: track the best bound across eligibility checks that reach this
    // point; once it stops improving meaningfully for COMB_TAILOFF_PATIENCE checks in a
    // row, disable exact comb separation for the rest of the search.
    if (tsp.comb_tailing_off) {
      if (tsp.comb_tailoff_triggered) return false;
      double bound = (where==GRB_CB_MIPSOL) ? getDoubleInfo(GRB_CB_MIPSOL_OBJBND)
                                             : getDoubleInfo(GRB_CB_MIPNODE_OBJBND);
      if (!tsp.comb_tailoff_last_bound_set) {
	tsp.comb_tailoff_last_bound = bound;
	tsp.comb_tailoff_last_bound_set = true;
      } else {
	double prev = tsp.comb_tailoff_last_bound;
	double rel_improve = (fabs(prev) > MY_EPS) ? fabs(bound-prev)/fabs(prev) : fabs(bound-prev);
	if (rel_improve < COMB_TAILOFF_REL_EPS) {
	  tsp.comb_tailoff_stall_count++;
	  if (tsp.comb_tailoff_stall_count >= COMB_TAILOFF_PATIENCE) {
	    tsp.comb_tailoff_triggered = true;
	    cout << "[comb separation] best bound tailed off -- disabling exact comb "
		 << "separation for the remainder of the search." << endl;
	    return false;
	  }
	} else {
	  tsp.comb_tailoff_stall_count = 0;
	}
	tsp.comb_tailoff_last_bound = bound;
      }
    }

    return true;
  }

  // ------------------------------------------------------------------------------------
  // Subtour elimination constraints (Dantzig-Fulkerson-Johnson), separated via a
  // Gomory-Hu tree. OneEdges/FracEdges are the edges with x[e]==1 and 0<x[e]<1 in the
  // current (integer or fractional) solution. Returns true if some violated constraint
  // was found and inserted with addLazy.
  bool InsertSubtourConstraints(vector<Edge> &OneEdges, vector<Edge> &FracEdges)
  {
    bool inserted = false;
    try {
      // --------------------------------------------------------------------------------
      // Use union-find to contract nodes (to obtain graph where each componente of g is contracted)
      Graph::NodeMap<int> aux_map(tsp.g);
      UnionFind<Graph::NodeMap<int> > UFNodes(aux_map);
      for (NodeIt v(tsp.g); v!=INVALID; ++v) UFNodes.insert(v);
      for (vector<Edge>::iterator e_it=OneEdges.begin(); e_it != OneEdges.end(); ++e_it)
	UFNodes.join(tsp.g.u(*e_it),tsp.g.v(*e_it));// No problem if they are in a same component
      // --------------------------------------------------------------------------------
      // Put in a separate set all edges that are not inside a component
      vector<Edge> CrossingEdges;
      for (EdgeIt e(tsp.g); e != INVALID; ++e)
	if (UFNodes.find(tsp.g.u(e)) != UFNodes.find(tsp.g.v(e)))
	  CrossingEdges.push_back(e);
      // --------------------------------------------------------------------------------
      // Generate an inverted list UFIndexToNode to find the node that represents a component
      vector<bool> ComponentIndex(tsp.NNodes);
      vector<Node> Index2h(tsp.NNodes);
      for(int i=0;i<tsp.NNodes;i++) ComponentIndex[i]=false;
      for (NodeIt v(tsp.g); v!=INVALID; ++v) ComponentIndex[UFNodes.find(v)]=true;
      // --------------------------------------------------------------------------------
      // Generate graph of components, add one node for each component and edges
      Graph h;
      EdgeValueMap h_capacity(h);
      for(int i=0;i<tsp.NNodes;i++)  // add nodes to the graph h
	if (ComponentIndex[i]) Index2h[i]=h.addNode();
      for (vector<Edge>::iterator e_it=FracEdges.begin(); e_it != FracEdges.end(); ++e_it){
	Node  u = tsp.g.u(*e_it),              v = tsp.g.v(*e_it),
	     hu = Index2h[UFNodes.find(u)],   hv = Index2h[UFNodes.find(v)];
	Edge a = h.addEdge(hu , hv );         // add edges to the graph h
	h_capacity[a] = (this->*solution_value)(x[*e_it]);
	// In the future, change this code to use only one edge, instead of paralel edges
      }
      // --------------------------------------------------------------------------------
      GomoryHu<Graph, EdgeValueMap> ght(h, h_capacity);   ght.run();
      // The Gomory-Hu tree is given as a rooted directed tree. Each node has
      // an arc that points to its father. The root node has father -1.
      // Remember that each arc in this tree represents a cut and the value of
      // the arc is the weight of the corresponding cut. So, if an arc has weight
      // less than 2, then we found a violated cut and in this case, we insert the
      // corresponding constraint.

      NodeBoolMap h_cutmap(h);
      for (NodeIt u(h); u != INVALID; ++u) {
	GRBLinExpr expr = 0;
	if (ght.predNode(u)==INVALID) continue; // skip the root node
	if (ght.predValue(u) > 2.0 - MY_EPS) continue; // value of the cut is good
	ght.minCutMap(u, ght.predNode(u), h_cutmap);  // now, we have a violated cut

	// scans the edges that cross some component and inserts the ones that belong to the cut
	for (vector<Edge>::iterator e_it=CrossingEdges.begin();e_it!=CrossingEdges.end();++e_it){
	  Node u=tsp.g.u(*e_it), v=tsp.g.v(*e_it),
	    hu = Index2h[UFNodes.find(u)], hv=Index2h[UFNodes.find(v)];
	  if (h_cutmap[hu] != h_cutmap[hv])  expr += x[*e_it]; 	}
	addLazy( expr >= 2 );
	inserted = true;
      }
    } catch (GRBException e) {
      cout << "Error code = " << e.getErrorCode() << endl;
      cout << e.getMessage() << endl;
    } catch (...) {  cout << "Error during subtour elimination separation..." << endl;   }
    return inserted;
  }


  // ------------------------------------------------------------------------------------
  // An interesting tasks to study valid constraints, is to see the fractional
  // optimal solution and try to obtain fast heuristics to obtain valid constraints.
  // For example, consider the support graph presented in
  // figures/tsp_frac_att532.pdf
  // If we remove the edges with x[e]==1, several components have odd number of nodes.
  // If C is an odd component of the support graph, the edges with x[e]==1 incident to
  // component C leads to a natural comb inequality, and therefore, it leads to a
  // simple heuristic separation of comb / 2-matching (blossom) constraints from the
  // connected components of the fractional support graph (edges e with 0<x_e<1, i.e.
  // FracEdges). A node touched by no fractional edge is not part of any component.
  //
  // Note that every node satisfies the degree equality sum_{e in delta(v)}
  // x_e = 2 exactly, so the fractional edges incident to v must themselves sum to an
  // integer; since each is strictly in (0,1), this forces v to have at least two
  // incident fractional edges. In the generic case, where v has exactly two (i.e. the
  // component H containing v is a simple cycle through all of H's nodes), their sum can
  // only be 1 (the sole integer strictly between 0 and 2), so v has exactly one
  // incident edge with x_e==1 -- whether that edge stays inside H or leaves it. Summing
  // this "exactly one x_e==1 edge per node" fact over all of H shows that the number of
  // x_e==1 edges leaving H (counting an edge with both ends in H twice) has the same
  // parity as |H|. Hence, for an ODD component H, an odd number of x_e==1 edges leave
  // H, each (generically) at a distinct vertex of H. Taking W:=H as the handle and
  // those crossing edges as teeth F gives a comb inequality
  //     sum_{e in delta(W)\F} x_e + sum_{e in F} (1-x_e)  >=  1,
  // which is violated at the current point with left-hand-side value exactly 0: every
  // trunk edge of delta(W)\F has x_e==0 (it cannot be fractional, since a fractional
  // edge touching H would already have been merged into H by the union-find below), and
  // every tooth has x_e==1, contributing 1-1=0. Because this relies on the "generic"
  // structure above (which need not hold, e.g. if some node of H has more than two
  // incident fractional edges), we still check at runtime that the crossing x_e==1
  // edges are odd in number and hit distinct vertices of H, and simply skip H when
  // that fails -- this is why the routine is a heuristic and not an exact separation
  // (that role is played by InsertCombTwoMatchingConstraints).
  //
  // Returns true (having inserted one comb inequality per valid odd component found),
  // or false if there is no odd component at all, or none of them checks out.
  bool HeuristicCombTwoMatchingConstraints(vector<Edge> &OneEdges, vector<Edge> &FracEdges)
  {
    int number_of_cuts = 0;
    bool inserted = false;
    try {
      // --------------------------------------------------------------------------------
      // Union-find over the nodes touched by some fractional edge, to build the
      // connected components of the fractional support graph.
      Graph::NodeMap<int> aux_map(tsp.g);
      UnionFind<Graph::NodeMap<int> > UFNodes(aux_map);
      NodeBoolMap touched(tsp.g);
      for (NodeIt v(tsp.g); v!=INVALID; ++v) touched[v] = false;
      for (vector<Edge>::iterator e_it=FracEdges.begin(); e_it!=FracEdges.end(); ++e_it) {
	Node u = tsp.g.u(*e_it), v = tsp.g.v(*e_it);
	if (!touched[u]) { UFNodes.insert(u); touched[u] = true; }
	if (!touched[v]) { UFNodes.insert(v); touched[v] = true; }
	UFNodes.join(u,v); // no problem if u,v are already in the same component
      }
      vector<vector<Node> > CompNodes(tsp.NNodes);
      for (NodeIt v(tsp.g); v!=INVALID; ++v)
	if (touched[v]) CompNodes[UFNodes.find(v)].push_back(v);

      // --------------------------------------------------------------------------------
      // For every odd component H, collect the x_e==1 edges leaving it (the candidate
      // teeth) and check they are odd in number and hit distinct vertices of H.
      NodeBoolMap inH(tsp.g), teethAtNode(tsp.g);
      for (NodeIt v(tsp.g); v!=INVALID; ++v) { inH[v]=false; teethAtNode[v]=false; }

      for (int comp=0; comp<tsp.NNodes; comp++) {
	vector<Node> &H = CompNodes[comp];
	if (H.empty() || H.size()%2==0) continue; // only nonempty, odd components (handles)

	for (size_t i=0;i<H.size();i++) inH[H[i]] = true;

	vector<Edge> teeth;
	vector<Node> teeth_inside_node; // the endpoint of each tooth that lies in H
	bool distinctVertices = true;
	for (vector<Edge>::iterator e_it=OneEdges.begin(); e_it!=OneEdges.end(); ++e_it) {
	  Node u = tsp.g.u(*e_it), v = tsp.g.v(*e_it);
	  bool uIn = inH[u], vIn = inH[v];
	  if (uIn == vIn) continue; // does not leave H
	  Node inNode = uIn ? u : v;
	  if (teethAtNode[inNode]) { distinctVertices = false; break; }
	  teethAtNode[inNode] = true;
	  teeth.push_back(*e_it);
	  teeth_inside_node.push_back(inNode);
	}

	if (distinctVertices && (teeth.size()%2==1)) {
	  GRBLinExpr expr = 0;
	  for (EdgeIt e(tsp.g); e!=INVALID; ++e) {
	    Node u = tsp.g.u(e), v = tsp.g.v(e);
	    if (inH[u] == inH[v]) continue; // does not cross H
	    expr += x[e]; // trunk contribution; teeth are corrected to (1-x_e) below
	  }
	  for (vector<Edge>::iterator t_it=teeth.begin(); t_it!=teeth.end(); ++t_it)
	    expr += (1.0 - 2.0*x[*t_it]); // turns a tooth's x_e term above into (1-x_e)
	  addLazy( expr >= 1 );
	  number_of_cuts++;
	  inserted = true;
	}

	for (size_t i=0;i<H.size();i++) inH[H[i]] = false; // reset maps for the next component
	for (size_t i=0;i<teeth_inside_node.size();i++) teethAtNode[teeth_inside_node[i]] = false;
      }
    } catch (GRBException e) {
      cout << "Error code = " << e.getErrorCode() << endl;
      cout << e.getMessage() << endl;
    } catch (...) {  cout << "Error during heuristic comb/2-matching separation..." << endl;   }
    // cout << "Inserted " << number_of_cuts << " heuristic comb 2-matching constraints.\n";
    return inserted;
  }

  
  // ------------------------------------------------------------------------------------
  // Comb / 2-matching (blossom) constraints, separated following the algorithm of
  // Letchford, Reinelt and Theis, "Odd Minimum Cut-Sets and b-Matchings Revisited"
  // (SIAM J. Discrete Math. 22(4), 2008), Section 3, Algorithm 2 (blossom minimization).
  //
  // THE FAMILY OF CUTS. For W subset V and teeth F subset delta(W) with |F| odd, the
  // blossom (comb) inequality sum_{e in E(W)} x_e + sum_{f in F} x_f <= |W|+(|F|-1)/2 is
  // valid for the TSP polytope (here b_i=2 and u_e=1 for every i,e). Using the degree
  // equalities sum_{e in delta(i)} x_e = 2, it is equivalent to the cut form used below:
  //     beta(W,F) := sum_{e in delta(W)\F} x_e + sum_{e in F} (1-x_e)  >=  1.
  // Each edge e contributes x_e if it is a "trunk" edge (e in delta(W)\F) or 1-x_e if it
  // is a "tooth" (e in F). So we give every edge a trunk cost c_e := x*_e and a tooth
  // cost c'_e := 1-x*_e (valid since u_e=1 is odd, per the paper's general recipe for
  // c_e,c'_e), and, for a fixed W, beta(W,F) is minimized by assigning to each crossing
  // edge whichever of c_e,c'_e is smaller, subject to the tooth set having odd size.
  //
  // WHY THE SEPARATION IS CORRECT. A violated inequality exists iff some W has
  // beta(W) := min{beta(W,F) : F subset delta(W), |F| odd} < 1 -- exactly the paper's
  // "blossom minimization problem" (their beta(U), eq. (10)). The paper proves that its
  // Algorithm 2 finds the global minimizer of beta(.) using a single Gomory-Hu tree, via
  // a T-join/T-odd-cut duality (their Theorem 4.1, due to Rizzi): let E' := {e : c'_e <
  // c_e} and let T' be the (even-size) set of vertices incident to an odd number of edges
  // of E'; then |E' cap delta(U)| is odd exactly when U is T'-odd (|T' cap U| odd), and
  // one of the T'-odd edges of the Gomory-Hu tree built with weights min(c_e,c'_e) always
  // induces the *global* minimum T'-odd cut of the graph -- the same Gomory-Hu fact
  // already used by InsertSubtourConstraints, here generalized from cut value to a
  // target parity. Hence scanning the |V|-1 edges of one cut-tree and, for each one,
  // checking whether the natural (cheapest per edge) choice already has the right parity
  // or otherwise paying the cheapest single flip to fix it, recovers beta(U) for the U
  // that minimizes it. So if no cut-tree edge yields beta(U) < 1, no W admits a violated
  // comb/2-matching inequality: the separation is exact, not just a heuristic.
  //   In this model T is empty: b_i=2 is even for every node, so no vertex is inherently
  // "odd", and the Padberg-Rao dummy vertex normally used to carry degree-constraint
  // slack is unnecessary because that slack s_i = b_i - sum_{e in delta(i)} x*_e is
  // always 0 (the degree constraints are equalities) -- it would only add zero-weight
  // edges, which never change a minimum cut. With T empty, "T'-odd" reduces to plainly
  // "|F| odd", which is the parity check implemented below.
  //
  // HOW THE SEPARATION IS DONE, step by step:
  //   1. Compute c_e = x*_e and c'_e = 1-x*_e for every edge, and build the Gomory-Hu
  //      tree of tsp.g with capacities min(c_e,c'_e).
  //   2. For every cut-tree edge, let W be the shore of the induced cut. Among the
  //      crossing edges delta(W), tentatively put in F0 every edge with c'_e < c_e (its
  //      cheaper option, ignoring parity); the sum of the per-edge cheaper costs equals
  //      the cut-tree edge's weight.
  //   3. If |F0| is odd, that sum already equals beta(W); otherwise flip (add to or
  //      remove from F0) the single crossing edge with smallest |c_e-c'_e|, paying that
  //      extra cost -- the cheapest way to fix the parity (closed-form formula given
  //      right after the paper's Algorithm 2).
  //   4. If the resulting beta(W) < 1, the inequality sum_{e in delta(W)\F} x_e +
  //      sum_{e in F} (1-x_e) >= 1 is violated at the current LP point and is added as a
  //      lazy constraint, with F built from F0 plus the parity flip (if any).
  //
  // PATH COMPRESSION (before step 1). Every node has at most two incident x_e==1 edges
  // (their values already sum to at most 2, its full degree). Call a node "interior"
  // when it has exactly two such edges: both of its edges then carry the identical
  // trunk/tooth cost pair (c_e,c'_e)=(1,0), so for ANY candidate handle W, whether an
  // interior node itself lands inside or outside W never changes the achievable value
  // or parity of a comb inequality -- it is always at least as good to keep it on the
  // same side as its one-path neighbours, since using one of its two edges as a
  // crossing edge is equally achievable by moving the cut to the neighbour instead (the
  // edges are interchangeable, being numerically identical). Hence a maximal one-path
  // with k>=3 edges (at least two consecutive interior nodes) can be safely collapsed,
  // merging all of its interior nodes into a single node, without losing any violated
  // comb inequality: only the path's two boundary edges can ever usefully become teeth,
  // and they stay distinct, addressable edges after the merge (this is the standard
  // "degree-2 pass-through", or series, reduction used before min-cut computations).
  // Unlike InsertSubtourConstraints -- which contracts *every* x_e==1 edge together,
  // since subtour elimination never needs to tell individual x_e==1 edges apart -- here
  // we must only contract the interior ones, so that each one-path's two extreme edges
  // remain separately addressable as tooth candidates. The Gomory-Hu tree is then built
  // on this smaller, contracted graph, which is exact (not a heuristic): it can only
  // shrink the search, never lose a violated inequality that would have been found on
  // the uncontracted graph.
  bool InsertCombTwoMatchingConstraints(vector<Edge> &OneEdges, vector<Edge> &FracEdges)
  {
    bool inserted = false;
    int number_of_cuts = 0;
    try {
      // --------------------------------------------------------------------------------
      // c[e] = cost of e as a trunk edge, cCompl[e] = cost of e as a tooth. xe is
      // clamped to [0,1]: Gurobi's reported LP value can be a hair outside that range
      // (e.g. -1e-13 or 1+1e-9) due to solver tolerance, and without clamping that would
      // make cCompl[e]=1-xe slightly negative -- a negative Gomory-Hu/Preflow capacity,
      // which is outside what the max-flow code is meant to handle.
      EdgeValueMap c(tsp.g), cCompl(tsp.g);
      for (EdgeIt e(tsp.g); e != INVALID; ++e) {
	double xe = (this->*solution_value)(x[e]);
	if (xe < 0.0) xe = 0.0; else if (xe > 1.0) xe = 1.0;
	c[e] = xe;
	cCompl[e] = 1.0 - xe;
      }

      // --------------------------------------------------------------------------------
      // Union-find that merges only the interior nodes of each one-path (nodes with
      // exactly two incident x_e==1 edges), leaving every path's two boundary edges
      // uncontracted.
      Graph::NodeMap<int> degree_one(tsp.g);
      for (NodeIt v(tsp.g); v!=INVALID; ++v) degree_one[v] = 0;
      for (vector<Edge>::iterator e_it=OneEdges.begin(); e_it!=OneEdges.end(); ++e_it) {
	degree_one[tsp.g.u(*e_it)]++;
	degree_one[tsp.g.v(*e_it)]++;
      }
      Graph::NodeMap<int> aux_map(tsp.g);
      UnionFind<Graph::NodeMap<int> > UFNodes(aux_map);
      for (NodeIt v(tsp.g); v!=INVALID; ++v) UFNodes.insert(v);
      for (vector<Edge>::iterator e_it=OneEdges.begin(); e_it!=OneEdges.end(); ++e_it) {
	Node u = tsp.g.u(*e_it), v = tsp.g.v(*e_it);
	// join only if BOTH endpoints are interior: this can only be an edge strictly
	// inside a one-path, never one of its two boundary/tooth-candidate edges
	if (degree_one[u]==2 && degree_one[v]==2) UFNodes.join(u,v);
      }

      // --------------------------------------------------------------------------------
      // Build the contracted graph h (one node per union-find group) and, once, the
      // list of original tsp.g edges that cross between two different groups -- an edge
      // fully inside one group can never be a delta(W) edge of any candidate cut
      // derived from h, since both its endpoints are always forced to the same side.
      vector<Node> Rep2h(tsp.NNodes, INVALID);
      Graph h;
      EdgeValueMap h_capacity(h);
      vector<Edge> CrossingEdges;
      for (EdgeIt e(tsp.g); e != INVALID; ++e) {
	int ru = UFNodes.find(tsp.g.u(e)), rv = UFNodes.find(tsp.g.v(e));
	if (ru == rv) continue; // fully inside one group, never crosses
	CrossingEdges.push_back(e);
	if (Rep2h[ru]==INVALID) Rep2h[ru] = h.addNode();
	if (Rep2h[rv]==INVALID) Rep2h[rv] = h.addNode();
	Edge he = h.addEdge(Rep2h[ru], Rep2h[rv]);
	h_capacity[he] = min(c[e], cCompl[e]);
      }
      // If no edge crosses between two different groups, the whole graph collapsed
      // into a single union-find group (e.g. OneEdges already forms a full Hamiltonian
      // cycle, a complete integral tour: every node is then "interior" and gets merged
      // together, and since tsp.g is complete every other edge is absorbed too) -- h is
      // left with zero nodes in that case. There is then no candidate cut to examine
      // (nothing to separate), and LEMON's GomoryHu requires at least one node, so skip.
      if (CrossingEdges.empty()) return inserted;

      GomoryHu<Graph, EdgeValueMap> ght(h, h_capacity);   ght.run();

      NodeBoolMap h_cutmap(h);
      for (NodeIt hu(h); hu != INVALID; ++hu) {
	if (ght.predNode(hu)==INVALID) continue; // skip the root node
	ght.minCutMap(hu, ght.predNode(hu), h_cutmap); // candidate shore W, in the contracted graph

	// Scan the (precomputed) crossing edges of tsp.g that cross THIS candidate cut:
	// collect them, their total min-cost (baseWeight), how many would tentatively
	// become teeth (nTeeth), and the crossing edge with the smallest gap |c_e-c'_e|
	// (the cheapest one to flip, if needed).
	vector<Edge> crossing;
	double baseWeight = 0.0, bestGap = DBL_MAX;
	int nTeeth = 0;
	Edge bestGapEdge = INVALID;
	for (vector<Edge>::iterator e_it=CrossingEdges.begin(); e_it!=CrossingEdges.end(); ++e_it) {
	  Edge e = *e_it;
	  Node hu_e = Rep2h[UFNodes.find(tsp.g.u(e))], hv_e = Rep2h[UFNodes.find(tsp.g.v(e))];
	  if (h_cutmap[hu_e] == h_cutmap[hv_e]) continue; // does not cross this cut
	  crossing.push_back(e);
	  baseWeight += min(c[e], cCompl[e]);
	  if (cCompl[e] < c[e]) nTeeth++;
	  double gap = fabs(c[e]-cCompl[e]);
	  if (gap < bestGap) { bestGap = gap; bestGapEdge = e; }
	}
	if (crossing.empty()) continue;

	bool need_flip = (nTeeth % 2 == 0); // |F| must be odd (the set T is empty here)
	double blossomValue = baseWeight + (need_flip ? bestGap : 0.0);
	if (blossomValue > 1.0 - MY_EPS) continue; // inequality is not violated

	GRBLinExpr expr = 0;
	for (vector<Edge>::iterator e_it=crossing.begin(); e_it!=crossing.end(); ++e_it) {
	  Edge e = *e_it;
	  bool isTooth = (cCompl[e] < c[e]);
	  if (need_flip && e==bestGapEdge) isTooth = !isTooth;
	  if (isTooth) expr += (1.0 - x[e]); else expr += x[e];
	}
	addLazy( expr >= 1 );
	inserted = true;
	number_of_cuts++;
      }
    } catch (GRBException e) {
      cout << "Error code = " << e.getErrorCode() << endl;
      cout << e.getMessage() << endl;
    } catch (...) {  cout << "Error during comb/2-matching separation..." << endl;   }
    // cout << "Inserted " << number_of_cuts << " exact comb 2-matching constraints.\n";
    return inserted;
  }
  


  
  void callback()
  { // --------------------------------------------------------------------------------
    // get the correct function to obtain the values of the lp variables
    if  (where==GRB_CB_MIPSOL) // if this condition is true, all variables are integer
      {solution_value = &separation_routines::getSolution;}
    else if ((where==GRB_CB_MIPNODE) &&
      (getIntInfo(GRB_CB_MIPNODE_STATUS)==GRB_OPTIMAL))// node with optimal fractional solution
      {solution_value = &separation_routines::getNodeRel;}
    else return; // return, as this code do not take advantage of the other options

    // --------------------------------------------------------------------------------
    // Stores the edges with fractional values and integer values
    vector<Edge> FracEdges,OneEdges;
    // produces a subgraph h of g, with edges e with x[e]==1
    // contracted, so we can apply Gomory-Hu tree in a small graph
    for (EdgeIt e(tsp.g); e != INVALID; ++e) {
      if ((this->*solution_value)(x[e]) > 1-MY_EPS)
	OneEdges.push_back(e); // stores the edges with x[e]==1
      else if ((this->*solution_value)(x[e]) > MY_EPS)
	FracEdges.push_back(e); // includes edges with 0 < x[e] < 1
    }// define the subgraph with edges that have x[e]==1

    // Each family of cuts is now a single call to its own separation routine.
    bool ok_subtour = InsertSubtourConstraints(OneEdges, FracEdges);
    if (!ok_subtour) { // insert comb-2-matching constraints only if subtour constraints are satisfied
      // try the cheap heuristic first (if enabled), and only call the (more expensive)
      // exact Gomory-Hu-based separation (if enabled) when the heuristic is disabled or
      // did not find anything -- tsp.heuristic_two_comb and tsp.two_comb are independent
      // switches, so each one alone (or both, or neither) can be tested from the command
      // line via -hcomb/-comb. The exact call is further throttled by ExactCombEligible()
      // (every-K-nodes / node budget / tailing-off, see -combk/-combdepth/-combtailoff).
      bool ok_heuristic_comb = false;
      if (tsp.heuristic_two_comb)
	ok_heuristic_comb = HeuristicCombTwoMatchingConstraints(OneEdges, FracEdges);
      if (!ok_heuristic_comb && tsp.two_comb && ExactCombEligible())
	{bool ok_comb = InsertCombTwoMatchingConstraints(OneEdges, FracEdges); (void)ok_comb;}
    }
  }
};


void ChangeNode(Node &a,Node &b){ Node c;  c = a; a = b; b = c; }
  
// This routine starts with some solution (current best or a random generated
// solution) and iteratively perturb changing some nodes and applying 2OPT.
bool TSP_Perturb2OPT(TSP_Data &tsp)
{
  Graph *g;
  int nchanges,i,j;
  g = &tsp.g;
  vector<Node> Circuit(tsp.NNodes), BestCircuit(tsp.NNodes);
  double BestCircuitValue;
  //nchanges = 2 (tests with some instances indicate that nchanges=1 is better
  nchanges = 1;

  // Start with a initial solution (if there is no solution, generate any sequence)
  if (tsp.BestCircuitValue < DBL_MAX) {
    BestCircuitValue = tsp.BestCircuitValue;
    for (int i=0; i<tsp.NNodes; i++) BestCircuit[i] = tsp.BestCircuit[i];
  } else {
    int i=0;
    BestCircuitValue = 0.0;
    for (NodeIt v(*g); v!=INVALID; ++v) BestCircuit[i++]=v;
    for (i=0;i<tsp.NNodes;i++) 
      BestCircuitValue += 
	tsp.AdjMat.Cost(BestCircuit[i] , BestCircuit[(i+1)%tsp.NNodes]);
  }

  for (int it=0;it<tsp.max_perturb2opt_it;it++) {
    if (!(it%100)) printf("[Heuristic: Perturbation+2OPT] it = %d (of %d)\n",it+1,tsp.max_perturb2opt_it);
    for (int k=0;k<tsp.NNodes;k++) Circuit[k] = BestCircuit[k];
    for (int nc=0;nc<nchanges;nc++) {
      i = (int) (drand48()*tsp.NNodes);  // get two random nodes and exchange
      j = (int) (drand48()*tsp.NNodes);  // their positions
      if (i!=j) ChangeNode(Circuit[i],Circuit[j]);
    }
    Heuristic_2_OPT(tsp.AdjMat,Circuit,BestCircuitValue,tsp.NNodes);
    if (BestCircuitValue < tsp.BestCircuitValue) { //update the best circuit used
      tsp.BestCircuitValue = BestCircuitValue;     // by the heuristic
      for (int i=0;i<tsp.NNodes;i++) {
	BestCircuit[i] = Circuit[i];
	tsp.BestCircuit[i] = Circuit[i];
      } } }
  return(true);
}

// Gives Gurobi tsp.BestCircuit (the tour found by the Perturb2OPT heuristic) as a MIP
// start: a complete, feasible assignment of Start values for every edge variable, so
// Gurobi has an incumbent from the very start of the search (node 0) instead of having
// to rediscover a first feasible tour on its own. Every edge gets an explicit Start
// (1.0 if it belongs to the tour, 0.0 otherwise) rather than leaving some undefined,
// since a full assignment removes any ambiguity for Gurobi's start-repair heuristic.
void SetMipStartFromCircuit(TSP_Data &tsp, Graph::EdgeMap<GRBVar>& x)
{
  NodeNodeMap Adj1(tsp.g), Adj2(tsp.g); // the (up to) two tour-neighbours of each node
  for (NodeIt v(tsp.g); v!=INVALID; ++v) { Adj1[v]=INVALID; Adj2[v]=INVALID; }
  for (int i=0;i<tsp.NNodes;i++) {
    Node u = tsp.BestCircuit[i], v = tsp.BestCircuit[(i+1)%tsp.NNodes];
    if (Adj1[u]==INVALID) Adj1[u]=v; else Adj2[u]=v;
    if (Adj1[v]==INVALID) Adj1[v]=u; else Adj2[v]=u;
  }
  for (EdgeIt e(tsp.g); e!=INVALID; ++e) {
    Node u = tsp.g.u(e), v = tsp.g.v(e);
    bool inTour = (Adj1[u]==v || Adj2[u]==v);
    x[e].set(GRB_DoubleAttr_Start, inTour ? 1.0 : 0.0);
  }
}


void ViewTspCircuit(TSP_Data &tsp)
{ Graph h;
  NodeStringMap h_vname(h);  // node names
  NodeNodeMap g2h(tsp.g);  // maps a node of g to a node of h
  NodePosMap h_posx(h);
  NodePosMap h_posy(h);

  // Make a graph h (from the nodes in g) inserting only the edges of the circuit
  for (NodeIt v(tsp.g); v!=INVALID; ++v) {
    Node hv=h.addNode();  g2h[v]=hv;
    h_posx[hv]=tsp.posx[v]; h_posy[hv]=tsp.posy[v];  h_vname[hv] = tsp.vname[v]; }
  // insert the edges
  for (int i=0;i<tsp.NNodes;i++) 
    h.addEdge(g2h[tsp.BestCircuit[i]] , g2h[tsp.BestCircuit[(i+1) % tsp.NNodes]]);
  GraphAttributes G(h,h_vname,h_posx,h_posy);
  //G.SetDefaultNodeAttrib("color=gray style=filled"); // display node numbers
  G.SetDefaultNodeAttrib("shape=point"); // do not display node number, only points
  G.SetLabel("TSP tour with cost "+DoubleToString(tsp.BestCircuitValue));
  G.View();
}


int main(int argc, char *argv[]) 
{
  int time_limit;
  double cutoff=0.0;
  Graph g;
  EdgeValueMap weight(g);
  NodeStringMap vname(g);
  NodePosMap   posx(g),posy(g);
  string filename,aux;

  int seed=1;


  // uncomment one of these lines to change default pdf reader, or insert new one
  //set_pdfreader("open");    // pdf reader for Mac OS X
  //set_pdfreader("xpdf");    // pdf reader for Linux
  //set_pdfreader("evince");  // pdf reader for Linux

  srand48(seed);
  time_limit = 3600; // solution must be obtained within time_limit seconds

  // --------------------------------------------------------------------------------
  // Command line: <graph_filename> [-hcomb 0|1] [-comb 0|1]
  //               [-combk K] [-combdepth D] [-combtailoff 0|1]
  //               [-mipstart 0|1] [-mipfocus N] [-heuristics F] [-norelheurtime T]
  // -hcomb 1/0 enables/disables the heuristic comb/2-matching separation
  // (HeuristicCombTwoMatchingConstraints); -comb 1/0 enables/disables the exact one
  // (InsertCombTwoMatchingConstraints). Both default to enabled (as in TSP_Data's
  // constructor). The next three throttle how often the exact separation actually runs
  // once -comb is on (see ExactCombEligible()): -combk K calls it only every K explored
  // nodes (default 1 = no thinning); -combdepth D calls it only while the explored node
  // count is <= D (default -1 = unlimited; Gurobi exposes no true tree-depth attribute,
  // so node count is used as an approximation); -combtailoff 1 disables it for the rest
  // of the run once the best bound stalls.
  //   The last four help Gurobi find good primal (incumbent) solutions earlier, which
  // matters most when there is no good incumbent yet: -mipstart 1/0 (default 1) gives
  // the Perturb2OPT tour to Gurobi as an explicit MIP start (see SetMipStartFromCircuit)
  // instead of only using it for the objective cutoff; -mipfocus N sets Gurobi's
  // GRB_IntParam_MIPFocus (1 = prioritize finding feasible solutions over proving
  // optimality/improving the bound); -heuristics F sets GRB_DoubleParam_Heuristics, the
  // fraction of runtime spent on primal heuristics (Gurobi's default is 0.05); and
  // -norelheurtime T sets GRB_DoubleParam_NoRelHeurTime, seconds spent running
  // heuristics on the original problem before the first LP relaxation is even solved
  // (only useful before any incumbent exists). -mipfocus/-heuristics/-norelheurtime are
  // left at Gurobi's own default unless explicitly passed (sentinel values below). All
  // are applied right after the tsp object (or the model, respectively) is constructed.
  bool heuristic_two_comb_opt = true, two_comb_opt = true;
  int comb_every_k_nodes_opt = 1;
  long long comb_node_budget_opt = -1;
  bool comb_tailing_off_opt = false;
  bool mipstart_opt = true;
  int mipfocus_opt = -1;             // -1 = leave at Gurobi's default
  double heuristics_opt = -1.0;      // -1 = leave at Gurobi's default
  double norelheurtime_opt = -1.0;   // -1 = leave at Gurobi's default
  for (int i=1; i<argc; i++) {
    string arg = argv[i];
    if ((arg=="-hcomb") && (i+1<argc)) { heuristic_two_comb_opt = (atoi(argv[++i])!=0); }
    else if ((arg=="-comb") && (i+1<argc)) { two_comb_opt = (atoi(argv[++i])!=0); }
    else if ((arg=="-combk") && (i+1<argc)) { comb_every_k_nodes_opt = atoi(argv[++i]); }
    else if ((arg=="-combdepth") && (i+1<argc)) { comb_node_budget_opt = atoll(argv[++i]); }
    else if ((arg=="-combtailoff") && (i+1<argc)) { comb_tailing_off_opt = (atoi(argv[++i])!=0); }
    else if ((arg=="-mipstart") && (i+1<argc)) { mipstart_opt = (atoi(argv[++i])!=0); }
    else if ((arg=="-mipfocus") && (i+1<argc)) { mipfocus_opt = atoi(argv[++i]); }
    else if ((arg=="-heuristics") && (i+1<argc)) { heuristics_opt = atof(argv[++i]); }
    else if ((arg=="-norelheurtime") && (i+1<argc)) { norelheurtime_opt = atof(argv[++i]); }
    else if (filename.empty()) filename = arg;
    else {cout<<"Unknown argument: "<<arg<<endl; exit(0);}
  }
  if (comb_every_k_nodes_opt < 1) comb_every_k_nodes_opt = 1;
  if (filename.empty()) {cout<< endl << "Usage: "<< argv[0]<<
      " <graph_filename> [-hcomb 0|1] [-comb 0|1] [-combk K] [-combdepth D] [-combtailoff 0|1]"<<endl <<
      "\t\t[-mipstart 0|1] [-mipfocus N] [-heuristics F] [-norelheurtime T]"<<endl << endl <<
      "Example:" << endl <<
      "\t" << argv[0] << " "<< getpath(argv[0])+"../instances/k_berlin52.gr" << endl <<
      "\t" << argv[0] << " "<< getpath(argv[0])+"../instances/k_att48.gr" << " -hcomb 0" << endl <<
      "\t" << argv[0] << " "<< getpath(argv[0])+"../instances/k_d198.gr" << " -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 0 -hcomb 1" << endl <<
      "\t" << argv[0] << " "<< getpath(argv[0])+"../instances/k_d493.gr" << " -mipfocus 1 -heuristics 0.25 -norelheurtime 10 -comb 0 -hcomb 1" << endl <<
      endl; exit(0);}

  else if (!FileExists(filename)) {cout<<"File "<<filename<<" does not exist."<<endl; exit(0);}

  // Read the graph
  if (!ReadGraph(filename,g,vname,posx,posy,weight))
    {cout<<"Error reading graph file "<<filename<<"."<<endl;exit(0);}

  TSP_Data tsp(g,vname,posx,posy,weight);
  tsp.heuristic_two_comb = heuristic_two_comb_opt; // set after the constructor, per the command line
  tsp.two_comb = two_comb_opt;
  tsp.comb_every_k_nodes = comb_every_k_nodes_opt;
  tsp.comb_node_budget = comb_node_budget_opt;
  tsp.comb_tailing_off = comb_tailing_off_opt;
  Graph::EdgeMap<GRBVar> x(g);

  try {
    GRBEnv env = GRBEnv();
    GRBModel model = GRBModel(env);
    model.getEnv().set(GRB_IntParam_LazyConstraints, 1);
    model.getEnv().set(GRB_IntParam_Seed, seed);
    // Left at Gurobi's own default unless explicitly requested on the command line.
    if (mipfocus_opt >= 0) model.getEnv().set(GRB_IntParam_MIPFocus, mipfocus_opt);
    if (heuristics_opt >= 0.0) model.getEnv().set(GRB_DoubleParam_Heuristics, heuristics_opt);
    if (norelheurtime_opt >= 0.0) model.getEnv().set(GRB_DoubleParam_NoRelHeurTime, norelheurtime_opt);
    model.set(GRB_StringAttr_ModelName, "Undirected TSP with GUROBI"); // name to the problem
    model.set(GRB_IntAttr_ModelSense, GRB_MINIMIZE); // is a minimization problem

    // Add one binary variable for each edge and also sets its cost in the objective function
    for (EdgeIt e(g); e!=INVALID; ++e) {
      aux = "x_"+vname[g.u(e)]+"_"+vname[g.v(e)];
      x[e] = model.addVar(0.0, 1.0, weight[e],GRB_BINARY,aux);  }

    model.update(); // run update to use model inserted variables

    // Add degree constraint for each node (sum of solution edges incident to a node is 2)
    for (NodeIt v(g); v!=INVALID; ++v) { GRBLinExpr expr;
      for (IncEdgeIt e(g,v); e!=INVALID; ++e) expr += x[e];
      model.addConstr(expr == 2 );  }

    if (time_limit >= 0) model.getEnv().set(GRB_DoubleParam_TimeLimit,time_limit);

    separation_routines cb = separation_routines(tsp , x);
    model.setCallback(&cb);
    
    tsp.max_perturb2opt_it = 200; //1000; // number of iterations used in heuristic TSP_Perturb2OPT
    TSP_Perturb2OPT(tsp);
    if (tsp.BestCircuitValue < DBL_MAX) {
      if (mipstart_opt) {
	// Give Gurobi the heuristic tour as an initial incumbent right from node 0
	// (see SetMipStartFromCircuit). This is incompatible with the "beat the
	// heuristic or prove infeasible" cutoff trick below: Gurobi would just discard
	// a start whose objective does not satisfy the cutoff, so when a MIP start is
	// used we skip that cutoff here and let Gurobi's normal bound-vs-incumbent gap
	// prove optimality instead.
	SetMipStartFromCircuit(tsp, x);
      } else {
	cutoff = tsp.BestCircuitValue-MY_EPS;
	// optimum value for gr_a280=2579, gr_xqf131=566.422, gr_d198=15780, gr_att532=27686
	if (cutoff > 0) model.getEnv().set(GRB_DoubleParam_Cutoff, cutoff );
      }
    }
    model.optimize();
    //note: if heuristic obtained optimal solution, the model is infeasible due to cuttof
    if (model.get(GRB_IntAttr_SolCount) > 0)  // if obtained at least one solution
      Update_Circuit(tsp,x); // Update the circuit in x to tsp circuit variable (if better)
  }catch (GRBException e) {
    cout << "Error code = " << e.getErrorCode() << endl;
    cout << e.getMessage() << endl;
    if (tsp.BestCircuitValue < DBL_MAX) {
      cout << "Heuristic obtained optimum solution"  << endl;}
    else { cout << "Graph is infeasible"  << endl; return 1; }
  }catch (...) {
    if (tsp.BestCircuitValue < DBL_MAX) {
      cout << "Heuristic obtained optimum solution"  << endl;}
    else { cout << "Graph is infeasible"  << endl; return 1; }}
  
  if (tsp.BestCircuitValue != DBL_MAX) ViewTspCircuit(tsp); //if heuristic or solver obtained solution
  return(1);
}
