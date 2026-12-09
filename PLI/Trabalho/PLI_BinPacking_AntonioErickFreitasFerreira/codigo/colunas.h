//----------------------------------------------------------------------
// Banco global de colunas.
//
// Uma coluna e um recipiente valido B (conjunto de itens com s(B) <= C e sem
// dois itens de uma mesma classe). O banco guarda TODAS as colunas geradas
// durante o algoritmo, em qualquer no da arvore, e garante que cada conjunto
// de itens aparece uma unica vez (Secao 10.5 do enunciado).
//
// O indice de uma coluna no banco nunca muda: a coluna c do banco corresponde
// a variavel x_c do modelo do Gurobi (ver mestre.h).
//----------------------------------------------------------------------
#ifndef COLUNAS_H
#define COLUNAS_H

#include <map>
#include <string>
#include <vector>
#include "binpacking.h"

struct Coluna {
  std::vector<int> itens;   // itens do recipiente, em ordem crescente
  long long carga;          // s(B), soma dos tamanhos dos itens
};

class BancoDeColunas {
public:
  explicit BancoDeColunas(const BinPackingData &dados) : dados_(dados) {}

  // Insere o recipiente `itens` (em qualquer ordem) e devolve o indice da sua
  // coluna. Se o mesmo conjunto ja existe, devolve o indice existente e
  // *nova = false. Lanca std::logic_error se o recipiente for invalido: isso
  // indica um erro de programacao (por exemplo, no pricing).
  int Adicionar(std::vector<int> itens, bool *nova = nullptr);

  // Verifica se `itens` (ordenados) formam um recipiente valido. Em caso
  // negativo, descreve o problema em *motivo.
  bool RecipienteValido(const std::vector<int> &itens, std::string *motivo) const;

  int Tamanho() const { return (int)colunas_.size(); }
  const Coluna &operator[](int c) const { return colunas_[c]; }

private:
  const BinPackingData &dados_;
  std::vector<Coluna> colunas_;                 // coluna c = colunas_[c]
  std::map<std::vector<int>, int> indice_;      // conjunto de itens -> c
};

#endif
