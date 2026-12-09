//----------------------------------------------------------------------
// Branch-and-price com branching de Ryan-Foster (Secoes 10.4 a 10.7).
//----------------------------------------------------------------------
#ifndef BNP_H
#define BNP_H

#include <chrono>
#include "binpacking.h"

// Executa o branch-and-price ate esgotar a arvore ou o tempo. Deve ser
// chamada depois da heuristica: a incumbente em `data` e usada como solucao
// inicial e os seus recipientes como colunas iniciais. Ao voltar,
// data.best_value/best_solution tem a melhor solucao e data.lower_bound o
// melhor limitante inferior provado (igual a best_value se a arvore foi
// esgotada).
void BranchAndPrice(BinPackingData &data, double time_limit,
                    const std::chrono::steady_clock::time_point &inicio);

#endif
