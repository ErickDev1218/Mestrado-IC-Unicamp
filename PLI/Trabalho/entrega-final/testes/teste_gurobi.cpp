//----------------------------------------------------------------------
// Teste minimo da instalacao do Gurobi (API C++).
//
// Monta o PL do problema mestre restrito (PMR) para a instancia do exemplo
// do enunciado (n = 8, C = 10), com as colunas {i} de cada item e as 4
// colunas da solucao otima {1,3}, {2,5}, {4,6,8}, {7}:
//
//   min sum_B x_B   s.a.  sum_{B : i in B} x_B = 1  (i = 1..8),  x_B >= 0
//
// e imprime o valor do PL, as variaveis positivas e as duais u_i (Pi).
//
// Compilar (a partir de testes/; troque gurobi130 pela biblioteca da sua
// versao do Gurobi, por exemplo gurobi120 para o 12.0):
//   g++ -std=c++17 -I$GUROBI_HOME/include teste_gurobi.cpp -o teste_gurobi \
//       -L$GUROBI_HOME/lib -Wl,-rpath,$GUROBI_HOME/lib -lgurobi_c++ -lgurobi130
//----------------------------------------------------------------------
#include <iostream>
#include <vector>
#include "gurobi_c++.h"

using namespace std;

int main() {
  const int n = 8;
  vector<vector<int> > cols;
  for (int i = 1; i <= n; i++) cols.push_back({i});               // colunas {i}
  cols.push_back({1, 3}); cols.push_back({2, 5});                  // solucao otima
  cols.push_back({4, 6, 8}); cols.push_back({7});

  try {
    GRBEnv env(true);
    env.set(GRB_IntParam_OutputFlag, 0);
    env.start();
    GRBModel model(env);

    // Uma restricao de igualdade por item, inicialmente vazia (lado esquerdo 0).
    vector<GRBConstr> row(n + 1);
    for (int i = 1; i <= n; i++)
      row[i] = model.addConstr(GRBLinExpr(0.0) == 1.0, "item" + to_string(i));

    // Cada coluna entra com custo 1 e coeficiente 1 nas linhas dos seus itens
    // (e assim que as colunas novas sao adicionadas no solver, em mestre.cpp).
    vector<GRBVar> x;
    for (size_t c = 0; c < cols.size(); c++) {
      GRBColumn col;
      for (int i : cols[c]) col.addTerm(1.0, row[i]);
      x.push_back(model.addVar(0.0, GRB_INFINITY, 1.0, GRB_CONTINUOUS, col));
    }

    model.optimize();
    cout << "status = " << model.get(GRB_IntAttr_Status)
         << " (2 = OPTIMAL), z_PMR = " << model.get(GRB_DoubleAttr_ObjVal) << endl;
    for (size_t c = 0; c < cols.size(); c++) {
      double v = x[c].get(GRB_DoubleAttr_X);
      if (v > 1e-9) {
        cout << "  x[{";
        for (size_t a = 0; a < cols[c].size(); a++) cout << (a ? "," : "") << cols[c][a];
        cout << "}] = " << v << endl;
      }
    }
    cout << "duais u_i:";
    for (int i = 1; i <= n; i++) cout << " " << row[i].get(GRB_DoubleAttr_Pi);
    cout << endl;
  } catch (GRBException &e) {
    cerr << "Erro do Gurobi " << e.getErrorCode() << ": " << e.getMessage() << endl;
    return 1;
  }
  return 0;
}
