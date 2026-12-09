//----------------------------------------------------------------------
// Pricing exato por programacao inteira (ver pricing_exato.h).
//----------------------------------------------------------------------
#include <algorithm>
#include "pricing_exato.h"

using namespace std;

static const double EPS_VALOR = 1e-9;   // valores <= isto contam como <= 0

PricingExato::PricingExato(GRBEnv &env, const InstanciaMochila &inst)
    : inst_(inst), modelo_(env) {
  modelo_.set(GRB_IntParam_Threads, 1);
  modelo_.set(GRB_IntAttr_ModelSense, GRB_MAXIMIZE);
  // Queremos alpha* exato (para o limitante de Farley ser o mais forte
  // possivel): gap relativo zero e gap absoluto minusculo.
  modelo_.set(GRB_DoubleParam_MIPGap, 0.0);
  modelo_.set(GRB_DoubleParam_MIPGapAbs, 1e-7);

  y_.resize(inst_.m);
  GRBLinExpr carga = 0;
  for (int e = 0; e < inst_.m; e++) {
    y_[e] = modelo_.addVar(0.0, 1.0, 0.0, GRB_BINARY);
    carga += (double)inst_.peso[e] * y_[e];
  }
  modelo_.addConstr(carga <= (double)inst_.capacidade, "capacidade");
  // Uma restricao por clique: no maximo um elemento de cada classe.
  for (size_t q = 0; q < inst_.cliques.size(); q++) {
    GRBLinExpr soma = 0;
    for (int e : inst_.cliques[q]) soma += y_[e];
    modelo_.addConstr(soma <= 1.0);
  }
  // Uma restricao por par extra (pares "separados" do branching).
  for (size_t p = 0; p < inst_.pares_extras.size(); p++)
    modelo_.addConstr(y_[inst_.pares_extras[p].first] +
                      y_[inst_.pares_extras[p].second] <= 1.0);
}

ResultadoExato PricingExato::Resolver(double limiar, double limite_tempo) {
  ResultadoExato res;
  int m = inst_.m;
  // Atualiza a funcao objetivo com os valores (duais) atuais. Elementos com
  // valor <= 0 sao fixados em 0 (UB = 0): nunca ajudam e encolhem o problema.
  vector<double> obj(m), ub(m);
  for (int e = 0; e < m; e++) {
    bool util = inst_.valor[e] > EPS_VALOR;
    obj[e] = util ? inst_.valor[e] : 0.0;
    ub[e] = util ? 1.0 : 0.0;
  }
  modelo_.set(GRB_DoubleAttr_Obj, y_.data(), obj.data(), m);
  modelo_.set(GRB_DoubleAttr_UB, y_.data(), ub.data(), m);
  modelo_.set(GRB_DoubleParam_TimeLimit, max(limite_tempo, 0.01));

  modelo_.optimize();
  res.tempo = modelo_.get(GRB_DoubleAttr_Runtime);
  int status = modelo_.get(GRB_IntAttr_Status);
  res.otimo = (status == GRB_OPTIMAL);
  try {
    res.limitante = modelo_.get(GRB_DoubleAttr_ObjBound);
  } catch (GRBException &) {
    res.limitante = 1e100;                // sem limitante disponivel
  }
  if (modelo_.get(GRB_IntAttr_SolCount) > 0) {
    double *yv = modelo_.get(GRB_DoubleAttr_X, y_.data(), m);
    for (int e = 0; e < m; e++)
      if (yv[e] > 0.5) {
        res.elementos.push_back(e);
        res.valor += inst_.valor[e];      // recalculado com os valores exatos
      }
    delete[] yv;
    res.achou = res.valor > limiar;
  }
  return res;
}
