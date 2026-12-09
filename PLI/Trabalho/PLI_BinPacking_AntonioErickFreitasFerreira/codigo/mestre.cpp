//----------------------------------------------------------------------
// Problema Mestre Restrito (ver mestre.h).
//----------------------------------------------------------------------
#include <algorithm>
#include <stdexcept>
#include "mestre.h"

using namespace std;

Mestre::Mestre(const BinPackingData &dados, BancoDeColunas &banco, GRBEnv &env)
    : dados_(dados), banco_(banco), modelo_(env), valor_(0.0) {
  modelo_.set(GRB_IntParam_Threads, 1);
  modelo_.set(GRB_IntAttr_ModelSense, GRB_MINIMIZE);
  // Uma restricao "= 1" por item, inicialmente sem variaveis. As colunas
  // entram depois, uma a uma, com coeficiente 1 nas linhas dos seus itens.
  linha_.resize(dados_.n + 1);
  for (int i = 1; i <= dados_.n; i++)
    linha_[i] = modelo_.addConstr(GRBLinExpr(0.0) == 1.0, "item_" + to_string(i));
  u_.assign(dados_.n + 1, 0.0);
  // Colunas que ja estejam no banco (se houver) entram no modelo.
  for (int c = 0; c < banco_.Tamanho(); c++) {
    GRBColumn col;
    for (int i : banco_[c].itens) col.addTerm(1.0, linha_[i]);
    var_.push_back(modelo_.addVar(0.0, GRB_INFINITY, 1.0, GRB_CONTINUOUS, col));
  }
}

int Mestre::AdicionarColuna(const vector<int> &itens, bool *nova) {
  bool eh_nova = false;
  int c = banco_.Adicionar(itens, &eh_nova);
  if (eh_nova) {
    if (c != (int)var_.size())
      throw logic_error("banco de colunas e modelo do Gurobi dessincronizados");
    GRBColumn col;
    for (int i : banco_[c].itens) col.addTerm(1.0, linha_[i]);
    // custo 1 (um recipiente), 0 <= x_c <= infinito
    var_.push_back(modelo_.addVar(0.0, GRB_INFINITY, 1.0, GRB_CONTINUOUS, col));
  }
  if (nova) *nova = eh_nova;
  return c;
}

void Mestre::DefinirAdmissivel(int c, bool admissivel) {
  var_[c].set(GRB_DoubleAttr_UB, admissivel ? GRB_INFINITY : 0.0);
}

void Mestre::DefinirAdmissiveis(const vector<char> &adm) {
  int m = (int)var_.size();
  vector<double> ub(m);
  for (int c = 0; c < m; c++) ub[c] = adm[c] ? GRB_INFINITY : 0.0;
  modelo_.set(GRB_DoubleAttr_UB, var_.data(), ub.data(), m);
}

bool Mestre::Resolver(double limite_tempo) {
  modelo_.set(GRB_DoubleParam_TimeLimit, max(limite_tempo, 0.01));
  modelo_.optimize();
  status_ = modelo_.get(GRB_IntAttr_Status);
  if (status_ != GRB_OPTIMAL) return false;

  valor_ = modelo_.get(GRB_DoubleAttr_ObjVal);
  // Leitura em lote (uma chamada para todas as variaveis/restricoes). O
  // Gurobi aloca o vetor devolvido com new[]; nos o liberamos com delete[].
  double *pi = modelo_.get(GRB_DoubleAttr_Pi, linha_.data() + 1, dados_.n);
  for (int i = 1; i <= dados_.n; i++) u_[i] = pi[i - 1];
  delete[] pi;
  int m = (int)var_.size();
  double *xv = modelo_.get(GRB_DoubleAttr_X, var_.data(), m);
  x_.assign(xv, xv + m);
  delete[] xv;
  return true;
}
