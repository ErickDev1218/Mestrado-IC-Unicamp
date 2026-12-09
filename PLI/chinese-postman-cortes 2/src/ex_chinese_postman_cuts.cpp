// Chinese Postman não direcionado via geração de cortes T.
#include <gurobi_c++.h>
#include <lemon/list_graph.h>
#include <lemon/gomory_hu.h>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "mygraphlib.h"
#include "myutils.h"

using namespace std;
using namespace lemon;

static const double EPS = 1e-7;

static bool UseTerminalColors(bool disabled_by_option) {
  if (disabled_by_option || getenv("NO_COLOR") != NULL) return false;
#ifdef _WIN32
  HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  if (handle == INVALID_HANDLE_VALUE || !GetConsoleMode(handle, &mode)) return false;
  return SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
  return isatty(fileno(stdout)) != 0;
#endif
}

static string Paint(const string& text, const char* ansi_color, bool colors) {
  return colors ? string("\033[") + ansi_color + "m" + text + "\033[0m" : text;
}

class CPP_Data {
public:
  CPP_Data(Graph& graph, NodeStringMap& names, EdgeValueMap& costs,
           Graph::EdgeMap<GRBVar>& variables)
      : g(graph), vname(names), weight(costs), x(variables), odd(graph), fracX(graph) {
    for (NodeIt v(g); v != INVALID; ++v) {
      int degree = 0;
      for (IncEdgeIt e(g, v); e != INVALID; ++e) ++degree;
      odd[v] = (degree % 2 == 1);
    }
  }

  Graph& g;
  NodeStringMap& vname;
  EdgeValueMap& weight;
  Graph::EdgeMap<GRBVar>& x;
  NodeBoolMap odd;       // T: vértices ímpares do grafo original
  EdgeValueMap fracX;    // solução atual da relaxação
};

// =====================================================================
// INÍCIO DA SEÇÃO A SER MODIFICADA
// =====================================================================
// Se existir S com |S inter T| ímpar e fracX(delta(S)) < 1-EPS, marque
// cutmap[v]=true sse v pertence a S e retorne true. Caso contrário, false.
//
// Versão esperada (sem enumerar subconjuntos):
//   1. Construa GomoryHu<Graph, EdgeValueMap> com capacidades data.fracX.
//   2. Para cada aresta (u, predNode(u)) da árvore, obtenha o lado do corte
//      por ght.minCutMap(u, ght.predNode(u), candidate).
//   3. Conte os vértices com data.odd[v] no lado candidate.
//   4. Se a contagem for ímpar e ght.predValue(u) < 1-EPS, copie candidate
//      para cutmap e retorne true.
//   5. Se nenhuma aresta da árvore produzir um corte violado, retorne false.
// Consulte REFERENCIAS.md para a leitura indicada e a adaptação solicitada.
bool FindViolatedTCut(CPP_Data& data, NodeBoolMap& cutmap) {
  for (NodeIt v(data.g); v != INVALID; ++v) cutmap[v] = false;

  // Construindo e rodando a arvore de Gomory-Hu com as capacidades fracionarias
  GomoryHu<Graph, EdgeValueMap> ght(data.g, data.fracX);
  ght.run();

  NodeBoolMap candidate(data.g);
  
  double min_cut_val = 1.0 - EPS;
  bool found_violation = false;

  for (NodeIt u(data.g); u != INVALID; ++u) {
    Node pred = ght.predNode(u);

    // Ignora raiz ou nos invalidos
    if (pred == INVALID || pred == u) {
      continue;
    }

    double cut_val = ght.predValue(u);

    // So avalia o corte se a capacidade for menor que o melhor ja encontrado
    if (cut_val >= min_cut_val) {
      continue;
    }

    // Obtem o lado do corte correspondente a aresta da arvore
    ght.minCutMap(u, pred, candidate);

    // Conta os vertices terminais/impares em S
    int count_odd = 0;
    for (NodeIt v(data.g); v != INVALID; ++v) {
      if (candidate[v] && data.odd[v]) {
        count_odd++;
      }
    }

    // Se |S inter T| for impar, temos um novo corte mais violado
    if (count_odd % 2 != 0) {
      min_cut_val = cut_val;
      found_violation = true;

      for (NodeIt v(data.g); v != INVALID; ++v) {
        cutmap[v] = candidate[v];
      }
    }
  }

  return found_violation;
}
// =====================================================================
// FIM DA SEÇÃO A SER MODIFICADA
// =====================================================================

static bool CheckAndAddCut(CPP_Data& data, NodeBoolMap& cutmap, GRBModel& model,
                           bool verbose) {
  int odd_inside = 0;
  double value = 0.0;
  GRBLinExpr expr = 0;
  for (NodeIt v(data.g); v != INVALID; ++v)
    if (cutmap[v] && data.odd[v]) ++odd_inside;
  for (EdgeIt e(data.g); e != INVALID; ++e) {
    if (cutmap[data.g.u(e)] != cutmap[data.g.v(e)]) {
      value += data.fracX[e];
      expr += data.x[e];
    }
  }
  if (odd_inside % 2 != 1) {
    cerr << "Erro: o separador devolveu um conjunto que não é T-ímpar.\n";
    return false;
  }
  if (value >= 1.0 - EPS) {
    cerr << "Erro: o corte devolvido não está violado; valor = " << value << ".\n";
    return false;
  }
  model.addConstr(expr >= 1.0);
  if (verbose)
    cout << "T-cut adicionado: x(delta(S))=" << value << ", |S inter T|=" << odd_inside << ".\n";
  return true;
}

// Verificação para instâncias pequenas; usada somente ao terminar a separação.
static bool CheckNoViolatedCutForSmallInstances(CPP_Data& data) {
  vector<Node> nodes;
  for (NodeIt v(data.g); v != INVALID; ++v) nodes.push_back(v);
  if (nodes.size() > 22) return true;  // não enumera instâncias grandes
  const int n = static_cast<int>(nodes.size());
  for (long long mask = 1; mask < (1LL << (n - 1)); ++mask) {
    NodeBoolMap inS(data.g, false);
    for (int i = 1; i < n; ++i) inS[nodes[i]] = (mask & (1LL << (i - 1)));
    int odd_inside = 0;
    double value = 0.0;
    for (NodeIt v(data.g); v != INVALID; ++v) if (inS[v] && data.odd[v]) ++odd_inside;
    if (odd_inside % 2 == 0) continue;
    for (EdgeIt e(data.g); e != INVALID; ++e)
      if (inS[data.g.u(e)] != inS[data.g.v(e)]) value += data.fracX[e];
    if (value < 1.0 - EPS) {
      cerr << "O separador não encontrou um T-cut violado: S={";
      bool first = true;
      for (int i = 1; i < n; ++i) if (inS[nodes[i]]) {
        if (!first) cerr << ", ";
        cerr << data.vname[nodes[i]]; first = false;
      }
      cerr << "}, x(delta(S))=" << value << ".\n";
      return false;
    }
  }
  return true;
}

static void PrintVerificationReport(CPP_Data& data, int iterations, int cuts_added,
                                    double objective, bool colors) {
  int original_odd = 0, positive_edges = 0;
  long long copied_edges = 0;
  bool integral = true, even_degrees = true;
  for (NodeIt v(data.g); v != INVALID; ++v) if (data.odd[v]) ++original_odd;
  for (EdgeIt e(data.g); e != INVALID; ++e) {
    const long long copies = llround(data.fracX[e]);
    if (fabs(data.fracX[e] - copies) > EPS) integral = false;
    if (copies > 0) ++positive_edges;
    copied_edges += copies;
  }
  if (integral) {
    for (NodeIt v(data.g); v != INVALID; ++v) {
      long long degree = 0;
      for (IncEdgeIt e(data.g, v); e != INVALID; ++e) degree += 1 + llround(data.fracX[e]);
      if (degree % 2 != 0) even_degrees = false;
    }
  } else {
    even_degrees = false;
  }

  const bool exhaustive = countNodes(data.g) <= 22;
  cout << "\n=== RELATÓRIO DE VERIFICAÇÃO ===\n";
  cout << "Instância: " << countNodes(data.g) << " vértices, " << countEdges(data.g) << " arestas.\n";
  cout << "Conjunto T: " << original_odd << " vértices ímpares.\n";
  cout << "Separação: " << iterations << " iterações; " << cuts_added << " T-cuts adicionados.\n";
  cout << fixed << setprecision(6) << "Custo adicional: " << objective << ".\n";
  cout << "Duplicações: " << copied_edges << " cópias em " << positive_edges << " arestas.\n";
  cout << "Integralidade: " << Paint(integral ? "OK" : "FALHOU", integral ? "32" : "31", colors) << ".\n";
  cout << "Paridade final: " << Paint(even_degrees ? "OK" : "FALHOU", even_degrees ? "32" : "31", colors) << ".\n";
  if (exhaustive)
    cout << "T-cuts: " << Paint("OK (verificação exaustiva)", "32", colors) << ".\n";
  else
    cout << "T-cuts: " << Paint("OK (certificado pelo separador)", "32", colors)
         << "; enumeração desativada para n > 22.\n";
  const bool valid = integral && even_degrees;
  cout << "Resultado: " << Paint(valid ? "SOLUÇÃO VÁLIDA" : "SOLUÇÃO INVÁLIDA",
                                  valid ? "1;32" : "1;31", colors) << ".\n";
}

// Misma infraestructura GraphAttributes + Graphviz usada por los ejemplos TSP.
static void ViewSolution(CPP_Data& data, NodePosMap& posx, NodePosMap& posy) {
  GraphAttributes picture(data.g, data.vname, posx, posy);
  picture.SetImageFactor(1.4);
  picture.SetDefaultNodeAttrib("shape=ellipse style=filled fillcolor=white");
  picture.SetDefaultEdgeAttrib("color=gray70 penwidth=1.2");
  picture.SetDefaultEdgeFontSize(11);
  picture.SetLabel("Chinese Postman: azul = aresta adicionada; vermelho = vertice de T");
  for (NodeIt v(data.g); v != INVALID; ++v) {
    if (data.odd[v]) {
      picture.SetColor(v, "firebrick3");
      picture.SetStyle(v, "filled,bold");
    }
  }
  for (EdgeIt e(data.g); e != INVALID; ++e) {
    if (data.fracX[e] > EPS) {
      picture.SetColor(e, "dodgerblue3");
      picture.SetAttrib(e, "penwidth=3.5");
      picture.SetLabel(e, data.fracX[e]);
    }
  }
  picture.View();  // genera PDF con Graphviz y lo abre con el visor configurado
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    cout << "Uso: " << argv[0] << " <instancia.gr> [--view] [--no-color] [--quiet]\n";
    return 1;
  }
  bool view = false, no_color = false, quiet = false;
  for (int i = 2; i < argc; ++i) {
    const string option(argv[i]);
    if (option == "--view") view = true;
    else if (option == "--no-color") no_color = true;
    else if (option == "--quiet") quiet = true;
    else {
      cerr << "Opção desconhecida: " << option << ". Use --view, --no-color ou --quiet.\n";
      return 1;
    }
  }
  const bool colors = UseTerminalColors(no_color);
  Graph g;
  EdgeValueMap weight(g);
  NodeStringMap vname(g);
  NodePosMap posx(g), posy(g);
  if (!ReadGraph(argv[1], g, vname, posx, posy, weight)) {
    cerr << "Não foi possível ler " << argv[1] << ".\n";
    return 1;
  }

  try {
    GRBEnv env = GRBEnv();
    GRBModel model = GRBModel(env);
    if (quiet) model.set(GRB_IntParam_OutputFlag, 0);
    model.set(GRB_StringAttr_ModelName, "Chinese Postman - T cuts");
    model.set(GRB_IntAttr_ModelSense, GRB_MINIMIZE);
    Graph::EdgeMap<GRBVar> x(g);
    for (EdgeIt e(g); e != INVALID; ++e) {
      string name = "x_" + vname[g.u(e)] + "_" + vname[g.v(e)];
      x[e] = model.addVar(0.0, GRB_INFINITY, weight[e], GRB_CONTINUOUS, name);
    }
    model.update();
    CPP_Data data(g, vname, weight, x);

    int cuts_added = 0;
    for (int iteration = 1; iteration <= 10000; ++iteration) {
      model.optimize();
      if (model.get(GRB_IntAttr_SolCount) == 0) {
        cerr << "Gurobi não encontrou solução para o modelo mestre.\n";
        return 1;
      }
      for (EdgeIt e(g); e != INVALID; ++e) data.fracX[e] = x[e].get(GRB_DoubleAttr_X);

      NodeBoolMap cutmap(g, false);
      if (!FindViolatedTCut(data, cutmap)) {
        if (!CheckNoViolatedCutForSmallInstances(data)) return 3;
        if (!quiet) cout << "Não foram encontrados mais T-cuts violados.\n";
        const double objective = model.get(GRB_DoubleAttr_ObjVal);
        PrintVerificationReport(data, iteration, cuts_added, objective, colors);
        cout << "Arestas adicionadas (multiplicidade > 0):\n";
        for (EdgeIt e(g); e != INVALID; ++e)
          if (data.fracX[e] > EPS)
            cout << "  " << vname[g.u(e)] << " " << vname[g.v(e)]
                 << " : " << data.fracX[e] << "\n";
        if (view) ViewSolution(data, posx, posy);
        return 0;
      }
      if (!CheckAndAddCut(data, cutmap, model, !quiet)) return 2;
      ++cuts_added;
    }
    cerr << "Limite de iterações atingido.\n";
    return 2;
  } catch (GRBException& error) {
    cerr << "Erro do Gurobi " << error.getErrorCode() << ": " << error.getMessage() << "\n";
    return 1;
  }
}
