//----------------------------------------------------------------------
// Heuristica de arredondamento (ver arredondamento.h).
//----------------------------------------------------------------------
#include <algorithm>
#include "arredondamento.h"

using namespace std;

ResultadoArredondamento HeuristicaArredondamento(GRBEnv &env, const BinPackingData &data,
                                                 const BancoDeColunas &banco,
                                                 int incumbente, int lb_global,
                                                 double limite_tempo) {
  ResultadoArredondamento res;
  int m = banco.Tamanho();
  GRBModel modelo(env);
  modelo.set(GRB_IntParam_Threads, 1);
  modelo.set(GRB_DoubleParam_TimeLimit, max(limite_tempo, 0.01));
  modelo.set(GRB_DoubleParam_Cutoff, incumbente - 0.5);
  modelo.set(GRB_DoubleParam_BestObjStop, lb_global + 1e-6);

  // Uma variavel binaria por coluna do banco; a expressao de cobertura de
  // cada item acumula as variaveis das colunas que o contem.
  vector<GRBVar> x(m);
  vector<GRBLinExpr> cobre(data.n + 1);
  for (int c = 0; c < m; c++) {
    x[c] = modelo.addVar(0.0, 1.0, 1.0, GRB_BINARY);
    for (int i : banco[c].itens) cobre[i] += x[c];
  }
  for (int i = 1; i <= data.n; i++) modelo.addConstr(cobre[i] >= 1.0);

  modelo.optimize();
  res.tempo = modelo.get(GRB_DoubleAttr_Runtime);
  if (modelo.get(GRB_IntAttr_SolCount) == 0) return res;   // nada melhor

  // Reparo: percorre as colunas escolhidas (as maiores primeiro) e mantem em
  // cada uma so os itens ainda nao atribuidos. Recipientes vazios somem.
  double *xv = modelo.get(GRB_DoubleAttr_X, x.data(), m);
  vector<int> escolhidas;
  for (int c = 0; c < m; c++)
    if (xv[c] > 0.5) escolhidas.push_back(c);
  delete[] xv;
  sort(escolhidas.begin(), escolhidas.end(), [&](int a, int b) {
    return banco[a].itens.size() > banco[b].itens.size();
  });
  vector<char> atribuido(data.n + 1, 0);
  for (int c : escolhidas) {
    vector<int> B;
    for (int i : banco[c].itens)
      if (!atribuido[i]) { atribuido[i] = 1; B.push_back(i); }
    if (!B.empty()) res.recipientes.push_back(B);
  }
  res.achou = (int)res.recipientes.size() < incumbente;
  return res;
}
