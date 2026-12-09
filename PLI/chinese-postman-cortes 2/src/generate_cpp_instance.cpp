// Gerador de instâncias .gr conexas para Chinese Postman.
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "mygraphlib.h"

using namespace std;
using namespace lemon;

static int random_int(int upper_exclusive) { return static_cast<int>(lrand48() % upper_exclusive); }

int main(int argc, char* argv[]) {
  if (argc != 6) {
    cerr << "Uso: " << argv[0] << " <n> <arestas_extras> <peso_max> <seed> <saida.gr>\n";
    return 1;
  }
  const int n = atoi(argv[1]);
  const int extra = atoi(argv[2]);
  const int max_weight = atoi(argv[3]);
  const long seed = atol(argv[4]);
  if (n < 2 || extra < 0 || max_weight < 1 || extra > (n - 1) * (n - 2) / 2) {
    cerr << "Parâmetros inválidos.\n";
    return 1;
  }
  srand48(seed);
  Graph g;
  NodeStringMap vname(g);
  NodePosMap posx(g), posy(g);
  EdgeValueMap weight(g);
  vector<Node> nodes(n);
  for (int i = 0; i < n; ++i) {
    nodes[i] = g.addNode();
    vname[nodes[i]] = "V" + to_string(i + 1);
    posx[nodes[i]] = 100 + random_int(900);
    posy[nodes[i]] = 100 + random_int(900);
  }
  set<pair<int, int> > present;
  auto add_edge = [&](int a, int b) {
    if (a > b) swap(a, b);
    present.insert(make_pair(a, b));
    Edge e = g.addEdge(nodes[a], nodes[b]);
    weight[e] = 1 + random_int(max_weight);
  };
  // Árvore aleatória para garantir conectividade.
  for (int v = 1; v < n; ++v) add_edge(v, random_int(v));
  int inserted = 0;
  while (inserted < extra) {
    int a = random_int(n), b = random_int(n);
    if (a == b) continue;
    if (a > b) swap(a, b);
    if (present.count(make_pair(a, b))) continue;
    add_edge(a, b);
    ++inserted;
  }
  ofstream out(argv[5]);
  if (!out) { cerr << "Não foi possível abrir " << argv[5] << ".\n"; return 1; }
  out << "nnodes nedges type\n" << countNodes(g) << " " << countEdges(g) << " graph\n";
  out << "nodename posx posy\n";
  for (NodeIt v(g); v != INVALID; ++v) out << vname[v] << " " << posx[v] << " " << posy[v] << "\n";
  out << "endpoint1 endpoint2 weight\n";
  for (EdgeIt e(g); e != INVALID; ++e)
    out << vname[g.u(e)] << " " << vname[g.v(e)] << " " << weight[e] << "\n";
  cout << "Instância conexa escrita em " << argv[5] << ": n=" << n
       << ", m=" << countEdges(g) << ", seed=" << seed << ".\n";
}
