//----------------------------------------------------------------------
// Heuristica de arredondamento (Secao 10.6 do enunciado, opcional).
//
// Pede ao Gurobi a melhor solucao inteira do problema de COBERTURA restrito
// a TODAS as colunas do banco global:
//
//   min sum_B x_B   s.a.  sum_{B : i in B} x_B >= 1  (i = 1..n),  x_B in {0,1}
//
// Decisoes de projeto:
//  * cobertura (>= 1) em vez de particao (= 1): mais flexivel. Uma solucao de
//    cobertura com itens repetidos e REPARADA retirando cada item repetido
//    de todos os recipientes exceto um; um subconjunto de recipiente valido
//    continua valido, e o numero de recipientes nao aumenta (recipientes que
//    ficam vazios sao descartados);
//  * todas as colunas do banco, inclusive as proibidas no no corrente pelo
//    branching: toda coluna do banco e um recipiente valido do problema
//    ORIGINAL, de modo que o resultado e uma solucao viavel do problema;
//  * Cutoff = incumbente - 0.5 (so interessam solucoes melhores que a
//    incumbente) e BestObjStop = limitante global (uma solucao com esse
//    valor e otima; nao adianta continuar).
// O valor obtido e usado APENAS como incumbente, nunca como limitante.
//----------------------------------------------------------------------
#ifndef ARREDONDAMENTO_H
#define ARREDONDAMENTO_H

#include <vector>
#include "binpacking.h"
#include "colunas.h"
#include "gurobi_c++.h"

struct ResultadoArredondamento {
  bool achou = false;                          // solucao melhor que a incumbente?
  std::vector<std::vector<int> > recipientes;  // solucao reparada (particao)
  double tempo = 0.0;                          // segundos gastos
};

ResultadoArredondamento HeuristicaArredondamento(GRBEnv &env, const BinPackingData &data,
                                                 const BancoDeColunas &banco,
                                                 int incumbente, int lb_global,
                                                 double limite_tempo);

#endif
