//----------------------------------------------------------------------
// Problema de pricing: mochila com conflitos (Secao 10.4 do enunciado).
//
//   alpha* = max  sum_{e in B} valor[e]
//            s.a. sum_{e in B} peso[e] <= capacidade
//                 B nao contem dois elementos em conflito
//
// Existe coluna de custo reduzido negativo se, e somente se, alpha* > 1.
//
// O pricing e GENERICO: trabalha com "elementos" e nao com itens. No no raiz
// os elementos sao os itens (valor = dual u_i, peso = s_i). Nos demais nos da
// arvore, os elementos sao os GRUPOS de itens (Lema 9), com valor u(G), peso
// s(G) e conflitos herdados das classes e dos pares "separados".
//
// Elementos com valor <= 0 sao ignorados: retira-los de um recipiente valido
// mantem o recipiente valido e nao diminui o seu valor.
//----------------------------------------------------------------------
#ifndef PRICING_H
#define PRICING_H

#include <utility>
#include <vector>

// Os conflitos sao guardados de duas formas complementares:
//  * cliques: conjuntos de elementos dois a dois em conflito (as classes de
//    conflito). Usadas pelo pricing exato, que escreve UMA restricao
//    sum_{e in clique} y_e <= 1 por clique -- mais forte na relaxacao linear
//    do que uma restricao y_e + y_f <= 1 por par.
//  * pares_extras: pares em conflito que nao vem de uma clique (os pares
//    "separados" do branching). Viram restricoes de aresta.
// Em ambos os casos, a matriz `conflito` e as listas `vizinhos` sao
// atualizadas, e sao elas que a heuristica usa.
struct InstanciaMochila {
  int m = 0;                                  // numero de elementos (0..m-1)
  long long capacidade = 0;
  std::vector<double> valor;                  // valor[e] (dual)
  std::vector<long long> peso;                // peso[e] > 0
  std::vector<std::vector<char> > conflito;   // conflito[e][f] = 1 se e,f conflitam
  std::vector<std::vector<int> > vizinhos;    // lista de adjacencia de `conflito`
  std::vector<std::vector<int> > cliques;     // cliques de conflito (>= 2 elementos)
  std::vector<std::pair<int, int> > pares_extras;  // conflitos fora das cliques

  void Redimensionar(int m_);                 // aloca tudo para m_ elementos
  void AdicionarClique(const std::vector<int> &clique);  // elementos distintos
  void AdicionarConflito(int e, int f);       // par extra e,f em conflito (e != f)

private:
  bool MarcarPar(int e, int f);               // true se o par era novo
};

// Resultado de uma chamada ao pricing.
struct ResultadoPricing {
  bool achou = false;            // encontrou B com valor(B) > limiar?
  std::vector<int> elementos;    // a melhor coluna encontrada (elementos de B)
  double valor = 0.0;            // valor(B) = sum valor[e]
  int estrategia = 0;            // 1 = H1 (guloso), 2 = H2 (multi-inicio)
};

// Pricing heuristico em cascata:
//   H1: um guloso por valor/peso decrescente (regra de Dantzig);
//   H2: so se H1 falhar, um guloso por semente: para cada elemento j com
//       valor > 0, comeca com B = {j} e completa com o guloso.
// Devolve a MELHOR coluna encontrada com valor > limiar (K = 1 coluna por
// iteracao). Se nao achar, resultado.achou = false -- o que NAO prova que
// nao exista coluna (so o pricing exato prova).
ResultadoPricing PricingHeuristico(const InstanciaMochila &inst, double limiar);

#endif
