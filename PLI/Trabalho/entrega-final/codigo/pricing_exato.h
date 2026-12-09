//----------------------------------------------------------------------
// Pricing exato: a mochila com conflitos resolvida como programa inteiro
// pelo Gurobi (permitido pelo enunciado, Secao 10.1, item 4).
//
//   alpha* = max  sum_e valor[e] * y_e
//            s.a. sum_e peso[e] * y_e <= capacidade
//                 sum_{e in K} y_e <= 1        para cada clique K (classes)
//                 y_e + y_f <= 1               para cada par extra {e,f}
//                 y_e in {0,1};  y_e = 0 se valor[e] <= 0
//
// O modelo e montado UMA vez por instancia de mochila (isto e, uma vez por no
// da arvore): as restricoes nao mudam durante a geracao de colunas do no, so
// os coeficientes da funcao objetivo (as duais). A cada chamada, so atualizamos
// Obj e UB das variaveis.
//
// IMPORTANTE: todo certificado usa o LIMITANTE do Gurobi (ObjBound), que e
// sempre >= alpha*, e nunca o valor da solucao encontrada (ObjVal). Assim,
// mesmo se a otimizacao for interrompida por tempo, o limitante de Farley
// z_PMR / max(1, ObjBound) continua valido.
//----------------------------------------------------------------------
#ifndef PRICING_EXATO_H
#define PRICING_EXATO_H

#include <vector>
#include "gurobi_c++.h"
#include "pricing.h"

struct ResultadoExato {
  bool otimo = false;           // o Gurobi provou a otimalidade?
  double limitante = 1e100;     // ObjBound: limitante superior de alpha*
  bool achou = false;           // encontrou B com valor(B) > limiar?
  std::vector<int> elementos;   // melhor coluna encontrada
  double valor = 0.0;           // valor(B) da melhor coluna encontrada
  double tempo = 0.0;           // segundos gastos no Gurobi
};

class PricingExato {
public:
  // `inst` deve continuar existindo enquanto este objeto for usado: a cada
  // chamada de Resolver, os valores atuais de inst.valor sao lidos.
  PricingExato(GRBEnv &env, const InstanciaMochila &inst);

  ResultadoExato Resolver(double limiar, double limite_tempo);

private:
  const InstanciaMochila &inst_;
  GRBModel modelo_;
  std::vector<GRBVar> y_;
};

#endif
