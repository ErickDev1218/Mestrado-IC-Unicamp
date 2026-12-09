//----------------------------------------------------------------------
// Branch-and-price com branching de Ryan-Foster (ver bnp.h).
//
// Roteiro (Secao 10.7 do enunciado):
//   1. colunas iniciais: {i} de cada item + recipientes da heuristica;
//   2. para cada no (melhor limitante primeiro; empate: mais profundo):
//      a. grupos = componentes de (I, T); grupo invalido -> poda (Lema 9a);
//      b. PMR do no = colunas admissiveis do banco global (as demais com
//         UB = 0) + as colunas {G} de cada grupo;
//      c. geracao de colunas: heuristica (H1 -> H2) e, se ela falhar, exato,
//         ate o exato nao encontrar coluna (Lema 6c); o limitante de Farley
//         (Lema 6b) e usado para podar o no antes disso e quando o tempo acaba;
//      d. heuristica de arredondamento (Secao 10.6), na raiz e a cada 50 nos
//         processados: pode melhorar a incumbente, nunca o limitante;
//      e. limitante >= incumbente -> poda;
//      f. solucao do PL inteira -> incumbente, poda;
//      g. senao, par de grupos com phi mais proximo de 1/2 -> filhos
//         "juntos" e "separados".
//   3. limitante global = menor limitante entre os nos abertos.
//----------------------------------------------------------------------
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <queue>
#include <string>
#include <vector>
#include "bnp.h"
#include "colunas.h"
#include "mestre.h"
#include "pricing.h"
#include "pricing_exato.h"
#include "arredondamento.h"

using namespace std;
typedef chrono::steady_clock::time_point Instante;

// Uma coluna so e aceita pelo pricing se o seu custo reduzido for menor que
// -EPS_CR, isto e, se u(B) > 1 + EPS_CR. A tolerancia evita "melhorias" que
// sao apenas ruido numerico das duais, que fariam o laco nunca terminar.
static const double EPS_CR = 1e-6;
// Tolerancia para decidir se um valor do PL (x ou phi) e inteiro.
static const double EPS_INT = 1e-6;

// Uso do limitante de Farley (Lema 6b) na geracao de colunas de um no:
//  * sempre: (i) limitante do no quando o tempo acaba (Secao 10.4) e
//    (ii) poda do no assim que ceil(Farley) >= incumbente (Secao 10.5:
//    o limitante pode vir "do pricing exato ... ou pelo Lema 6(b)");
//  * PARADA_ANTECIPADA_FARLEY: (iii) parar a geracao de colunas e ramificar
//    quando ceil(Farley) = ceil(z_PMR), pois o teto de z_LP ja esta
//    determinado. E correto (a Proposicao 7 vale para qualquer x que
//    satisfaca as igualdades), mas o resumo da Secao 10.7(b) pede gerar
//    colunas "ate que o exato nao encontre coluna". Decisao do projeto:
//    seguir o texto literal (false). O valor true fica para experimentos; as
//    vezes em que a parada teria ocorrido sao contadas mesmo com false.
static const bool PARADA_ANTECIPADA_FARLEY = false;

static double Decorrido(const Instante &inicio) {
  return chrono::duration<double>(chrono::steady_clock::now() - inicio).count();
}

// Limitante inteiro a partir de um limitante real z de OPT: ceil(z - 1e-6).
// A tolerancia evita que 3.0000000001 (ruido do Gurobi) vire 4.
static int ArredondaLimitante(double z) { return (int)ceil(z - 1e-6); }

static void ImprimeConjunto(ostream &out, const vector<int> &itens) {
  out << "{";
  for (size_t a = 0; a < itens.size(); a++) out << (a ? "," : "") << itens[a];
  out << "}";
}

static void ImprimePares(ostream &out, const vector<pair<int, int> > &pares) {
  out << "{";
  for (size_t a = 0; a < pares.size(); a++)
    out << (a ? "," : "") << "(" << pares[a].first << "," << pares[a].second << ")";
  out << "}";
}

//======================================================================
// Nos da arvore: cada no guarda as listas completas T e D.
//======================================================================
struct No {
  vector<pair<int, int> > juntos;      // T: pares que devem ficar juntos
  vector<pair<int, int> > separados;   // D: pares que devem ficar separados
  double lb = 0.0;                     // limitante inferior (real) do no
  int profundidade = 0;
  long id = 0;                         // ordem de criacao
};

// Ordem de exploracao: menor limitante (arredondado) primeiro;
// empate: mais profundo primeiro; empate: o mais antigo (o filho "juntos" e
// criado antes do "separados"). priority_queue devolve o "maior", entao o
// comparador diz quando `a` tem MENOS prioridade que `b`.
struct MenorPrioridade {
  bool operator()(const No &a, const No &b) const {
    int la = ArredondaLimitante(a.lb), lb = ArredondaLimitante(b.lb);
    if (la != lb) return la > lb;
    if (a.profundidade != b.profundidade) return a.profundidade < b.profundidade;
    return a.id > b.id;
  }
};

//======================================================================
// Grupos de um no (Lema 9): componentes conexas do grafo (I, T).
//======================================================================

// Union-find (uniao-busca) com compressao de caminho.
struct UniaoBusca {
  vector<int> pai;
  explicit UniaoBusca(int n) : pai(n) { iota(pai.begin(), pai.end(), 0); }
  int Raiz(int x) {
    while (pai[x] != x) { pai[x] = pai[pai[x]]; x = pai[x]; }
    return x;
  }
  void Une(int a, int b) { pai[Raiz(a)] = Raiz(b); }
};

struct Grupos {
  vector<int> de;                  // de[i] = grupo do item i (i = 1..n)
  vector<vector<int> > itens;      // itens[g] = itens do grupo g (ordenados)
  vector<long long> tam;           // tam[g] = s(G)
  int Quantidade() const { return (int)itens.size(); }
};

// Calcula os grupos do no. Devolve false (com o motivo) se algum grupo e
// invalido -- nesse caso nenhuma solucao respeita as decisoes do no.
static bool CalculaGrupos(const BinPackingData &data, const No &no, Grupos &G,
                          string &motivo) {
  int n = data.n;
  UniaoBusca ub(n + 1);
  for (const pair<int, int> &p : no.juntos) ub.Une(p.first, p.second);
  G.de.assign(n + 1, -1);
  G.itens.clear();
  G.tam.clear();
  vector<int> id_da_raiz(n + 1, -1);
  for (int i = 1; i <= n; i++) {          // numera os grupos na ordem dos itens
    int r = ub.Raiz(i);
    if (id_da_raiz[r] < 0) {
      id_da_raiz[r] = G.Quantidade();
      G.itens.push_back(vector<int>());
      G.tam.push_back(0);
    }
    int g = id_da_raiz[r];
    G.de[i] = g;
    G.itens[g].push_back(i);
    G.tam[g] += data.size[i];
  }
  // Lema 9(a): grupo invalido -> poda.
  for (int g = 0; g < G.Quantidade(); g++) {
    if (G.tam[g] > data.C) {
      motivo = "grupo com tamanho > C";
      return false;
    }
    const vector<int> &it = G.itens[g];
    for (size_t a = 0; a < it.size(); a++)
      for (size_t b = a + 1; b < it.size(); b++)
        if (data.Conflict(it[a], it[b])) {
          motivo = "grupo com dois itens de uma mesma classe";
          return false;
        }
  }
  for (const pair<int, int> &p : no.separados)
    if (G.de[p.first] == G.de[p.second]) {
      motivo = "par separado dentro de um grupo";
      return false;
    }
  return true;
}

//======================================================================
// Admissibilidade de uma coluna no no: contem cada grupo inteiro ou nenhum
// item dele, e nenhum par de D.
//======================================================================
class FiltroAdmissivel {
public:
  FiltroAdmissivel(const BinPackingData &data, const Grupos &G,
                   const vector<pair<int, int> > &D)
      : G_(G), D_(D), cont_(G.Quantidade(), 0), dentro_(data.n + 1, 0) {}

  bool operator()(const vector<int> &itens) {
    bool ok = true;
    for (int i : itens) { cont_[G_.de[i]]++; dentro_[i] = 1; }
    for (int i : itens)
      if (cont_[G_.de[i]] != (int)G_.itens[G_.de[i]].size()) { ok = false; break; }
    if (ok)
      for (const pair<int, int> &p : D_)
        if (dentro_[p.first] && dentro_[p.second]) { ok = false; break; }
    for (int i : itens) { cont_[G_.de[i]] = 0; dentro_[i] = 0; }   // limpa
    return ok;
  }

private:
  const Grupos &G_;
  const vector<pair<int, int> > &D_;
  vector<int> cont_;      // cont_[g] = itens do grupo g na coluna testada
  vector<char> dentro_;   // dentro_[i] = 1 se o item i esta na coluna testada
};

//======================================================================
// Instancia de mochila do no: um elemento por grupo (Lema 9b).
//   peso = s(G), valor = u(G) (preenchido a cada iteracao);
//   cliques: para cada classe S_t, os grupos que tocam S_t (um recipiente
//            tem no maximo um item de S_t, e cada grupo valido tem no
//            maximo um item de S_t);
//   pares extras: os pares de D, entre os grupos dos seus itens.
//======================================================================
static void MontaMochilaNo(const BinPackingData &data, const Grupos &G, const No &no,
                           InstanciaMochila &mochila) {
  int m = G.Quantidade();
  mochila.Redimensionar(m);
  mochila.capacidade = data.C;
  for (int g = 0; g < m; g++) mochila.peso[g] = G.tam[g];
  vector<int> marca(m, -1);
  for (int t = 0; t < data.k; t++) {
    vector<int> clique;
    for (int i : data.cls[t]) {
      int g = G.de[i];
      if (marca[g] != t) { marca[g] = t; clique.push_back(g); }
    }
    mochila.AdicionarClique(clique);      // ignora cliques de 1 elemento
  }
  for (const pair<int, int> &p : no.separados)
    mochila.AdicionarConflito(G.de[p.first], G.de[p.second]);
}

//======================================================================
// Geracao de colunas de um no (Secao 10.4 e Lema 6).
//======================================================================
struct EstatisticasCG {
  int iteracoes = 0;       // PLs resolvidos
  int por_h1 = 0;          // colunas encontradas pelo guloso H1
  int por_h2 = 0;          // colunas encontradas pelo multi-inicio H2
  int chamadas_exato = 0;  // chamadas ao pricing exato
  int por_exato = 0;       // colunas encontradas pelo exato
  double tempo_exato = 0;  // segundos gastos no pricing exato
  int oportunidades_farley = 0;  // nos em que ceil(Farley) = ceil(z_PMR) ocorreu
                                 // (a parada antecipada teria disparado)
};

enum StatusCG {
  CG_CONVERGIU,     // exato provou alpha* <= 1: z_PMR = z_LP (Lema 6c)
  CG_FARLEY,        // parada antecipada: ceil(Farley) = ceil(z_PMR)
  CG_PODA,          // ceil(Farley) >= incumbente: o no pode ser podado
  CG_TEMPO          // o tempo acabou (ou o PL nao foi resolvido)
};
static const char *NOME_STATUS[] = {"convergiu", "parada por Farley",
                                    "poda por Farley", "interrompida"};

struct ResultadoCG {
  StatusCG status = CG_TEMPO;
  double lb = -1e100;   // melhor limitante REAL provado para z_LP do no
};

//   resolve o PL do PMR -> duais u -> valor[e] = u(itens do elemento e)
//   -> heuristica (H1 -> H2): achou? adiciona e repete
//   -> senao, EXATO: alpha = ObjBound >= alpha*, Farley = z_PMR / max(1, alpha);
//        - alpha <= 1 (+tol): convergiu, z_PMR = z_LP (Lema 6c);
//        - achou coluna: adiciona; se ceil(Farley) >= incumbente, para (poda);
//          senao repete (ver PARADA_ANTECIPADA_FARLEY).
// `admissivel` e uma checagem de depuracao: toda coluna gerada no no deve ser
// admissivel nele (por construcao, deve ser sempre verdade).
static ResultadoCG GeracaoDeColunas(Mestre &mestre,
                                    InstanciaMochila &mochila,
                                    const vector<vector<int> > &itens_do_elemento,
                                    PricingExato &exato, int incumbente,
                                    function<bool(const vector<int> &)> admissivel,
                                    bool detalhar, double time_limit,
                                    const Instante &inicio, EstatisticasCG &est) {
  ResultadoCG res;
  bool oportunidade_contada = false;
  while (true) {
    double resta = time_limit - Decorrido(inicio);
    if (resta <= 0.0) { res.status = CG_TEMPO; return res; }
    if (!mestre.Resolver(resta)) {
      if (time_limit - Decorrido(inicio) > 0.05)
        cout << "[CG] ERRO: PL do PMR nao resolvido (status " << mestre.UltimoStatus()
             << ")" << endl;
      res.status = CG_TEMPO;
      return res;
    }
    est.iteracoes++;
    double z = mestre.Valor();

    const vector<double> &u = mestre.Duais();
    for (int e = 0; e < mochila.m; e++) {
      mochila.valor[e] = 0.0;
      for (int i : itens_do_elemento[e]) mochila.valor[e] += u[i];
    }

    // 1) heuristica
    vector<int> elementos;
    string origem;
    double valor_col = 0.0;
    ResultadoPricing rh = PricingHeuristico(mochila, 1.0 + EPS_CR);
    if (rh.achou) {
      elementos = rh.elementos;
      valor_col = rh.valor;
      origem = rh.estrategia == 1 ? "H1" : "H2";
      if (rh.estrategia == 1) est.por_h1++; else est.por_h2++;
    } else {
      // 2) exato, so porque a heuristica falhou
      resta = time_limit - Decorrido(inicio);
      if (resta <= 0.0) { res.status = CG_TEMPO; return res; }
      ResultadoExato rx = exato.Resolver(1.0 + EPS_CR, resta);
      est.chamadas_exato++;
      est.tempo_exato += rx.tempo;
      double alfa = max(1.0, rx.limitante);
      double farley = z / alfa;           // Lema 6(b): z_LP >= z_PMR / alfa
      res.lb = max(res.lb, farley);
      if (detalhar)
        cout << fixed << setprecision(4) << "[CG] it " << est.iteracoes
             << ": z_PMR = " << z << "  EXATO: alpha <= " << rx.limitante
             << (rx.otimo ? " (otimo)" : " (interrompido)")
             << "  Farley: z_LP >= " << farley << defaultfloat << endl;
      if (!rx.achou) {
        res.status = rx.limitante <= 1.0 + EPS_CR ? CG_CONVERGIU : CG_TEMPO;
        return res;
      }
      elementos = rx.elementos;
      valor_col = rx.valor;
      origem = "EXATO";
      est.por_exato++;
    }

    vector<int> itens;                    // traduz elementos -> itens originais
    for (int e : elementos)
      for (int i : itens_do_elemento[e]) itens.push_back(i);
    sort(itens.begin(), itens.end());
    if (!admissivel(itens)) {
      cout << "[CG] ERRO: o pricing gerou uma coluna NAO admissivel no no: ";
      ImprimeConjunto(cout, itens);
      cout << endl;
      res.status = CG_TEMPO;
      return res;
    }
    bool nova = false;
    mestre.AdicionarColuna(itens, &nova);

    if (detalhar) {
      cout << fixed << setprecision(4) << "[CG] it " << est.iteracoes
           << ": z_PMR = " << z << "  " << origem << " -> ";
      ImprimeConjunto(cout, itens);
      cout << "  custo reduzido " << 1.0 - valor_col << defaultfloat << endl;
    }
    if (!nova) {
      // Uma coluna admissivel ja esta no PMR (UB infinito); com o PL otimo
      // ela teria custo reduzido >= 0. Se acontecer, e erro numerico: paramos
      // para nao entrar em laco.
      cout << "[CG] AVISO: o pricing devolveu uma coluna que ja esta no PMR" << endl;
      res.status = CG_TEMPO;
      return res;
    }
    // Usos do limitante de Farley. So ha Farley novo nas iteracoes em que o
    // exato rodou; nas outras, res.lb nao mudou.
    if (origem == "EXATO") {
      int lb_int = ArredondaLimitante(res.lb);
      if (lb_int >= incumbente) { res.status = CG_PODA; return res; }      // (ii)
      if (lb_int >= ArredondaLimitante(z)) {                               // (iii)
        if (!oportunidade_contada) { est.oportunidades_farley++; oportunidade_contada = true; }
        if (PARADA_ANTECIPADA_FARLEY) { res.status = CG_FARLEY; return res; }
      }
    }
  }
}

//======================================================================
// Branching de Ryan-Foster.
//======================================================================

// phi(G,G') = soma de x_B sobre as colunas B que contem os grupos G e G'.
// Devolve o par de grupos com phi fracionario mais proximo de 1/2 (decisao
// D1) como um par de itens representantes (o primeiro item de cada grupo).
// Devolve false se todos os phi forem inteiros (pela Proposicao 7, isso so
// acontece se x for inteira).
static bool EscolhePar(const BancoDeColunas &banco, const vector<double> &x,
                       const Grupos &G, pair<int, int> &par, double &phi_par) {
  map<pair<int, int>, double> phi;
  vector<int> gs;
  for (int c = 0; c < (int)x.size(); c++) {
    if (x[c] <= EPS_INT) continue;
    gs.clear();                           // grupos da coluna c (sem repeticao)
    for (int i : banco[c].itens) gs.push_back(G.de[i]);
    sort(gs.begin(), gs.end());
    gs.erase(unique(gs.begin(), gs.end()), gs.end());
    for (size_t a = 0; a < gs.size(); a++)
      for (size_t b = a + 1; b < gs.size(); b++) phi[make_pair(gs[a], gs[b])] += x[c];
  }
  double melhor = 2.0;
  bool achou = false;
  for (map<pair<int, int>, double>::iterator it = phi.begin(); it != phi.end(); ++it) {
    double f = it->second;
    if (f <= EPS_INT || f >= 1.0 - EPS_INT) continue;
    if (fabs(f - 0.5) < melhor) {
      melhor = fabs(f - 0.5);
      par = make_pair(G.itens[it->first.first][0], G.itens[it->first.second][0]);
      phi_par = f;
      achou = true;
    }
  }
  return achou;
}

// Se a solucao x do PMR e inteira, monta os recipientes (colunas com x = 1).
static bool SolucaoInteira(const BancoDeColunas &banco, const vector<double> &x,
                           vector<vector<int> > &recipientes) {
  recipientes.clear();
  for (int c = 0; c < (int)x.size(); c++) {
    if (x[c] > EPS_INT && x[c] < 1.0 - EPS_INT) return false;
    if (x[c] >= 1.0 - EPS_INT) recipientes.push_back(banco[c].itens);
  }
  return true;
}

//======================================================================
// A arvore.
//======================================================================
struct EstatisticasArvore {
  long processados = 0;     // nos cujo PL foi (ao menos parcialmente) resolvido
  long ramificados = 0;
  long podados_inviaveis = 0;   // grupo invalido (Lema 9a)
  long podados_limitante = 0;   // limitante >= incumbente
  long podados_inteiros = 0;    // solucao do PL inteira
  int prof_max = 0;
};

// Heuristica de arredondamento: quando e com quanto tempo.
static const long ARRED_INTERVALO = 50;           // a cada 50 nos processados
static const double ARRED_FRACAO_CHAMADA = 0.05;  // 5% de T por chamada...
static const double ARRED_MIN_CHAMADA = 0.2;      // ...com no minimo 0,2 s
static const double ARRED_MAX_CHAMADA = 10.0;     // ...e no maximo 10 s
static const double ARRED_FRACAO_TOTAL = 0.2;     // no maximo 20% de T no total

struct EstatisticasArred {
  int chamadas = 0;
  int sucessos = 0;          // chamadas que melhoraram a incumbente
  double gasto = 0.0;        // segundos (tempo real) gastos
};

void BranchAndPrice(BinPackingData &data, double time_limit, const Instante &inicio) {
  // Se o tempo ja acabou (por exemplo, T = 0), nem inicia o Gurobi: a
  // incumbente da heuristica e o limitante trivial ja estao em `data`.
  if (Decorrido(inicio) >= time_limit) {
    cout << "[B&P] tempo esgotado antes do branch-and-price" << endl;
    return;
  }
  GRBEnv env(true);                       // "true": so inicia apos os parametros
  env.set(GRB_IntParam_OutputFlag, 0);    // silencia o log do Gurobi
  env.start();

  BancoDeColunas banco(data);
  Mestre mestre(data, banco, env);
  for (int i = 1; i <= data.n; i++) mestre.AdicionarColuna(vector<int>(1, i));
  for (size_t b = 0; b < data.best_solution.size(); b++)
    mestre.AdicionarColuna(data.best_solution[b]);
  cout << "[B&P] colunas iniciais: " << mestre.NumColunas() << " (" << data.n
       << " unitarias + recipientes da heuristica)" << endl;

  int lb_inicial = data.lower_bound;      // limitante trivial (Fato 1)
  bool pequena = data.n <= 30;
  priority_queue<No, vector<No>, MenorPrioridade> abertos;
  long proximo_id = 0;
  No raiz;
  raiz.lb = lb_inicial;
  raiz.id = proximo_id++;
  abertos.push(raiz);

  EstatisticasArvore ea;
  EstatisticasCG est;                     // acumuladas em todos os nos
  EstatisticasArred arred;
  double ultimo_log = 0.0;

  while (!abertos.empty()) {
    if (Decorrido(inicio) >= time_limit) break;
    No no = abertos.top();
    abertos.pop();
    // A incumbente pode ter melhorado depois que o no foi criado.
    if (ArredondaLimitante(no.lb) >= data.best_value) { ea.podados_limitante++; continue; }

    // a. grupos
    Grupos G;
    string motivo;
    if (!CalculaGrupos(data, no, G, motivo)) {
      ea.podados_inviaveis++;
      if (pequena)
        cout << "[No " << no.id << "] podado (Lema 9a): " << motivo << endl;
      continue;
    }

    // b. PMR do no: so as colunas admissiveis + as colunas {G}
    FiltroAdmissivel filtro(data, G, no.separados);
    vector<char> adm(mestre.NumColunas());
    for (int c = 0; c < mestre.NumColunas(); c++) adm[c] = filtro(banco[c].itens);
    mestre.DefinirAdmissiveis(adm);
    for (int g = 0; g < G.Quantidade(); g++) mestre.AdicionarColuna(G.itens[g]);

    // c. geracao de colunas
    InstanciaMochila mochila;
    MontaMochilaNo(data, G, no, mochila);
    PricingExato exato(env, mochila);
    EstatisticasCG est_no;
    bool detalhar_cg = pequena && no.id == 0;
    ResultadoCG rcg = GeracaoDeColunas(
        mestre, mochila, G.itens, exato, data.best_value,
        [&filtro](const vector<int> &itens) { return filtro(itens); },
        detalhar_cg, time_limit, inicio, est_no);
    ea.processados++;
    ea.prof_max = max(ea.prof_max, no.profundidade);
    est.iteracoes += est_no.iteracoes;
    est.por_h1 += est_no.por_h1;
    est.por_h2 += est_no.por_h2;
    est.chamadas_exato += est_no.chamadas_exato;
    est.por_exato += est_no.por_exato;
    est.tempo_exato += est_no.tempo_exato;
    est.oportunidades_farley += est_no.oportunidades_farley;

    // O filho nunca tem limitante menor que o pai (so tem menos solucoes).
    no.lb = max(no.lb, rcg.lb);
    if (no.id == 0) {
      cout << fixed << setprecision(6) << "[Raiz] geracao de colunas "
           << NOME_STATUS[rcg.status] << ": z_PMR = " << mestre.Valor() << "  limitante: ";
      if (rcg.lb > -1e99) cout << rcg.lb;
      else cout << "nenhum (o pricing exato nao chegou a rodar)";
      cout << " => OPT >= " << ArredondaLimitante(no.lb)
           << "  (" << est_no.iteracoes << " iteracoes, " << mestre.NumColunas()
           << " colunas, " << est_no.chamadas_exato << " chamadas ao exato)"
           << defaultfloat << endl;
    }
    if (rcg.status == CG_TEMPO) {         // no nao terminado: continua aberto
      abertos.push(no);
      break;
    }

    // d. heuristica de arredondamento (Secao 10.6): na raiz e a cada
    // ARRED_INTERVALO nos processados, enquanto houver gap e orcamento.
    if (no.id == 0 || ea.processados % ARRED_INTERVALO == 0) {
      // limitante global: o menor entre o no corrente e os nos abertos
      int lb_glob = ArredondaLimitante(no.lb);
      if (!abertos.empty()) lb_glob = min(lb_glob, ArredondaLimitante(abertos.top().lb));
      lb_glob = max(lb_glob, lb_inicial);
      double por_chamada = min(max(ARRED_FRACAO_CHAMADA * time_limit, ARRED_MIN_CHAMADA),
                               ARRED_MAX_CHAMADA);
      double limite = min(por_chamada, min(ARRED_FRACAO_TOTAL * time_limit - arred.gasto,
                                           time_limit - Decorrido(inicio)));
      if (lb_glob < data.best_value && limite > 0.05) {
        double t0 = Decorrido(inicio);
        ResultadoArredondamento ra =
            HeuristicaArredondamento(env, data, banco, data.best_value, lb_glob, limite);
        arred.gasto += Decorrido(inicio) - t0;   // inclui a montagem do modelo
        arred.chamadas++;
        if (ra.achou) {
          string erro;
          if (!data.CheckSolution(ra.recipientes, erro)) {
            cout << "[Arred] ERRO: solucao inviavel: " << erro << endl;
          } else if (data.UpdateBest(ra.recipientes)) {
            arred.sucessos++;
            cout << "[Arred] no " << no.id << ": nova incumbente com " << data.best_value
                 << " recipientes (" << banco.Tamanho() << " colunas, " << fixed
                 << setprecision(2) << ra.tempo << "s)" << defaultfloat << endl;
          }
        }
      }
    }

    // e. poda por limitante
    int lb_int = ArredondaLimitante(no.lb);
    if (lb_int >= data.best_value) {
      ea.podados_limitante++;
      if (pequena)
        cout << "[No " << no.id << "] prof " << no.profundidade << ": LB " << lb_int
             << " >= incumbente " << data.best_value << " -> podado" << endl;
      continue;
    }

    // f. solucao inteira
    const vector<double> &x = mestre.Primais();
    vector<vector<int> > recipientes;
    if (SolucaoInteira(banco, x, recipientes)) {
      string erro;
      if (!data.CheckSolution(recipientes, erro)) {
        cout << "[No " << no.id << "] ERRO: solucao inteira do PL inviavel: " << erro << endl;
      } else if (data.UpdateBest(recipientes)) {
        cout << "[B&P] no " << no.id << " (prof " << no.profundidade
             << "): nova incumbente com " << data.best_value << " recipientes" << endl;
      }
      ea.podados_inteiros++;
      continue;
    }

    // g. branching de Ryan-Foster
    pair<int, int> par;
    double phi = 0.0;
    if (!EscolhePar(banco, x, G, par, phi)) {
      cout << "[No " << no.id << "] ERRO: x fracionaria sem par com phi fracionario" << endl;
      abertos.push(no);                   // mantem o no aberto (LB continua valido)
      break;
    }
    ea.ramificados++;
    if (pequena) {
      cout << fixed << setprecision(4) << "[No " << no.id << "] prof "
           << no.profundidade << " T=";
      ImprimePares(cout, no.juntos);
      cout << " D=";
      ImprimePares(cout, no.separados);
      cout << ": z_PMR = " << mestre.Valor() << ", LB " << lb_int
           << " -> ramifica no par (" << par.first << "," << par.second
           << "), phi = " << phi << defaultfloat << endl;
    }
    No juntos = no, separados = no;
    juntos.juntos.push_back(par);
    separados.separados.push_back(par);
    juntos.profundidade = separados.profundidade = no.profundidade + 1;
    juntos.id = proximo_id++;             // "juntos" e criado antes: sai antes
    separados.id = proximo_id++;
    abertos.push(juntos);
    abertos.push(separados);

    if (Decorrido(inicio) - ultimo_log >= 1.0) {   // progresso a cada segundo
      ultimo_log = Decorrido(inicio);
      int lb_glob = abertos.empty() ? data.best_value
                                    : ArredondaLimitante(abertos.top().lb);
      cout << "[B&P] " << setprecision(1) << fixed << ultimo_log << "s: nos "
           << ea.processados << ", abertos " << abertos.size() << ", LB "
           << max(lb_glob, lb_inicial) << ", incumbente " << data.best_value
           << ", colunas " << mestre.NumColunas() << defaultfloat << endl;
    }
  }

  // Limitante global: o menor entre os nos abertos (o topo da fila, que e
  // ordenada por limitante), nunca menor que o inicial; se a arvore foi
  // esgotada, a incumbente e otima.
  int lb_global;
  if (abertos.empty()) lb_global = data.best_value;
  else lb_global = max(lb_inicial, min(ArredondaLimitante(abertos.top().lb), data.best_value));
  if (lb_global > data.lower_bound) data.lower_bound = lb_global;

  cout << "[B&P] " << (abertos.empty() ? "arvore esgotada: solucao OTIMA"
                                       : "tempo esgotado com nos abertos")
       << endl
       << "[B&P] nos: processados " << ea.processados << ", ramificados "
       << ea.ramificados << ", podados (inviavel " << ea.podados_inviaveis
       << ", limitante " << ea.podados_limitante << ", inteiro "
       << ea.podados_inteiros << "), abertos " << abertos.size()
       << ", profundidade max " << ea.prof_max << endl
       << "[B&P] colunas: " << mestre.NumColunas() << " (H1 " << est.por_h1
       << ", H2 " << est.por_h2 << ", exato " << est.por_exato << "); PLs "
       << est.iteracoes << "; chamadas ao exato " << est.chamadas_exato << " ("
       << fixed << setprecision(2) << est.tempo_exato << "s)" << endl
       << "[B&P] nos em que a parada antecipada por Farley teria ocorrido: "
       << est.oportunidades_farley << (PARADA_ANTECIPADA_FARLEY ? " (ligada)" : " (desligada)")
       << endl
       << "[B&P] arredondamento: " << arred.chamadas << " chamadas, " << arred.sucessos
       << " com nova incumbente (" << arred.gasto << "s)" << defaultfloat << endl;
}
