//----------------------------------------------------------------------
// Banco global de colunas (ver colunas.h).
//----------------------------------------------------------------------
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include "colunas.h"

using namespace std;

bool BancoDeColunas::RecipienteValido(const vector<int> &itens, string *motivo) const {
  ostringstream o;
  if (itens.empty()) {
    if (motivo) *motivo = "recipiente vazio";
    return false;
  }
  long long carga = 0;
  for (size_t a = 0; a < itens.size(); a++) {
    int i = itens[a];
    if (i < 1 || i > dados_.n) {
      o << "item invalido " << i;
      if (motivo) *motivo = o.str();
      return false;
    }
    if (a > 0 && itens[a - 1] == i) {
      o << "item repetido " << i;
      if (motivo) *motivo = o.str();
      return false;
    }
    carga += dados_.size[i];
  }
  if (carga > dados_.C) {
    o << "carga " << carga << " > C = " << dados_.C;
    if (motivo) *motivo = o.str();
    return false;
  }
  for (size_t a = 0; a < itens.size(); a++)
    for (size_t b = a + 1; b < itens.size(); b++)
      if (dados_.Conflict(itens[a], itens[b])) {
        o << "itens em conflito " << itens[a] << " e " << itens[b];
        if (motivo) *motivo = o.str();
        return false;
      }
  return true;
}

int BancoDeColunas::Adicionar(vector<int> itens, bool *nova) {
  sort(itens.begin(), itens.end());       // forma canonica do conjunto
  map<vector<int>, int>::iterator it = indice_.find(itens);
  if (it != indice_.end()) {              // o conjunto ja esta no banco
    if (nova) *nova = false;
    return it->second;
  }
  string motivo;
  if (!RecipienteValido(itens, &motivo))
    throw logic_error("tentativa de inserir coluna invalida no banco: " + motivo);

  Coluna col;
  col.itens = itens;
  col.carga = 0;
  for (int i : itens) col.carga += dados_.size[i];
  int c = (int)colunas_.size();
  colunas_.push_back(col);
  indice_[itens] = c;
  if (nova) *nova = true;
  return c;
}
