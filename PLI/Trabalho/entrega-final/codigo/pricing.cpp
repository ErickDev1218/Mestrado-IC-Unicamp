//----------------------------------------------------------------------
// Pricing (ver pricing.h).
//----------------------------------------------------------------------
#include <algorithm>
#include "pricing.h"

using namespace std;

// Valores menores ou iguais a isto sao tratados como <= 0 (ruido numerico
// das duais do Gurobi).
static const double EPS_VALOR = 1e-9;

void InstanciaMochila::Redimensionar(int m_) {
  m = m_;
  valor.assign(m, 0.0);
  peso.assign(m, 0);
  conflito.assign(m, vector<char>(m, 0));
  vizinhos.assign(m, vector<int>());
  cliques.clear();
  pares_extras.clear();
}

bool InstanciaMochila::MarcarPar(int e, int f) {
  if (e == f || conflito[e][f]) return false;
  conflito[e][f] = conflito[f][e] = 1;
  vizinhos[e].push_back(f);
  vizinhos[f].push_back(e);
  return true;
}

void InstanciaMochila::AdicionarClique(const vector<int> &clique) {
  if (clique.size() < 2) return;          // clique de 1 elemento nao restringe nada
  for (size_t a = 0; a < clique.size(); a++)
    for (size_t b = a + 1; b < clique.size(); b++) MarcarPar(clique[a], clique[b]);
  cliques.push_back(clique);
}

void InstanciaMochila::AdicionarConflito(int e, int f) {
  if (MarcarPar(e, f)) pares_extras.push_back(make_pair(e, f));
}

// Candidatos (valor > 0) em ordem de valor/peso decrescente -- a ordem do
// guloso de Dantzig para a mochila. Empates: maior valor, depois menor indice.
static vector<int> OrdemGulosa(const InstanciaMochila &inst) {
  vector<int> ordem;
  for (int e = 0; e < inst.m; e++)
    if (inst.valor[e] > EPS_VALOR) ordem.push_back(e);
  sort(ordem.begin(), ordem.end(), [&](int a, int b) {
    // compara valor[a]/peso[a] com valor[b]/peso[b] sem dividir
    double ra = inst.valor[a] * inst.peso[b], rb = inst.valor[b] * inst.peso[a];
    if (ra != rb) return ra > rb;
    if (inst.valor[a] != inst.valor[b]) return inst.valor[a] > inst.valor[b];
    return a < b;
  });
  return ordem;
}

// Um guloso: comeca com B = {semente} (ou vazio, se semente < 0) e percorre
// `ordem`, inserindo cada elemento que cabe e nao conflita com B.
// `bloqueado[f]` = 1 se f ja esta em B ou conflita com algum elemento de B,
// de modo que o teste de conflito custa O(1).
static double Guloso(const InstanciaMochila &inst, const vector<int> &ordem,
                     int semente, vector<int> &B) {
  vector<char> bloqueado(inst.m, 0);
  long long carga = 0;
  double val = 0.0;
  B.clear();
  auto inserir = [&](int e) {
    B.push_back(e);
    carga += inst.peso[e];
    val += inst.valor[e];
    bloqueado[e] = 1;
    for (int f : inst.vizinhos[e]) bloqueado[f] = 1;
  };
  if (semente >= 0) inserir(semente);
  for (int e : ordem)
    if (!bloqueado[e] && carga + inst.peso[e] <= inst.capacidade) inserir(e);
  return val;
}

ResultadoPricing PricingHeuristico(const InstanciaMochila &inst, double limiar) {
  ResultadoPricing res;
  vector<int> ordem = OrdemGulosa(inst);
  vector<int> B;

  // H1: guloso puro.
  double v = Guloso(inst, ordem, -1, B);
  if (v > limiar) {
    res.achou = true; res.elementos = B; res.valor = v; res.estrategia = 1;
    return res;
  }

  // H2: uma tentativa por semente; guarda a melhor.
  double melhor = -1.0;
  vector<int> melhorB;
  for (int j : ordem) {
    v = Guloso(inst, ordem, j, B);
    if (v > melhor) { melhor = v; melhorB = B; }
  }
  if (melhor > limiar) {
    res.achou = true; res.elementos = melhorB; res.valor = melhor; res.estrategia = 2;
  }
  return res;
}
