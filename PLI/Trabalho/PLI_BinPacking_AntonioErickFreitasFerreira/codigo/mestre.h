//----------------------------------------------------------------------
// Problema Mestre Restrito (PMR), resolvido como PL pelo Gurobi.
//
//   (PMR)  min  sum_{c} x_c
//          s.a. sum_{c : i in B_c} x_c = 1     (i = 1..n)     <- dual u_i
//               0 <= x_c <= ub_c
//
// Decisoes de projeto:
//  * Restricoes de IGUALDADE, como em (M) do enunciado. As duais u_i sao
//    livres (podem ser negativas). Como toda coluna e nao vazia e tem
//    coeficientes 1, x_c <= 1 ja e implicado pelas igualdades, de modo que o
//    limite superior "natural" e infinito.
//  * UM UNICO modelo para a arvore inteira, espelhando o banco de colunas:
//    a variavel x_c corresponde a coluna c do banco. Uma coluna que nao e
//    admissivel no no corrente recebe ub_c = 0 (equivale a remove-la do PMR);
//    as admissiveis tem ub_c = infinito. Trocar de no so altera limites, e o
//    Gurobi reaproveita a base anterior (warm start).
//  * Com ub_c = 0, a dualidade forte continua dando sum_i u_i = z_PMR: o
//    termo dual do limite superior e multiplicado por ub_c = 0.
//----------------------------------------------------------------------
#ifndef MESTRE_H
#define MESTRE_H

#include <vector>
#include "binpacking.h"
#include "colunas.h"
#include "gurobi_c++.h"

class Mestre {
public:
  Mestre(const BinPackingData &dados, BancoDeColunas &banco, GRBEnv &env);

  // Insere o recipiente no banco e, se for novo, cria a variavel x_c no
  // modelo (admissivel). Devolve o indice c. Toda coluna deve entrar no banco
  // por aqui, para manter banco e modelo sincronizados.
  int AdicionarColuna(const std::vector<int> &itens, bool *nova = nullptr);

  // Ativa (ub = infinito) ou desativa (ub = 0) a coluna c no PMR.
  void DefinirAdmissivel(int c, bool admissivel);
  // O mesmo, para todas as colunas de uma vez (adm[c] para c = 0..): uma
  // unica chamada ao Gurobi. Usado ao entrar em um no da arvore.
  void DefinirAdmissiveis(const std::vector<char> &adm);

  // Status do Gurobi na ultima chamada de Resolver (GRB_OPTIMAL = 2, ...).
  int UltimoStatus() const { return status_; }

  // Resolve o PL com limite de tempo (segundos). Devolve true se o Gurobi
  // provou a otimalidade; so nesse caso Valor(), Duais() e Primais() sao
  // atualizados.
  bool Resolver(double limite_tempo);

  double Valor() const { return valor_; }
  const std::vector<double> &Duais() const { return u_; }      // u[i], i=1..n
  const std::vector<double> &Primais() const { return x_; }    // x[c], c=0..
  int NumColunas() const { return (int)var_.size(); }

private:
  const BinPackingData &dados_;
  BancoDeColunas &banco_;
  GRBModel modelo_;
  std::vector<GRBConstr> linha_;   // linha_[i] = restricao do item i (1..n)
  std::vector<GRBVar> var_;        // var_[c] = x_c
  double valor_;
  int status_ = 0;
  std::vector<double> u_, x_;
};

#endif
