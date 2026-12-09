# Bin Packing com Classes de Conflito — Branch-and-Price

**Programação Linear Inteira — Projeto 2** · 2º semestre de 2026 · Prof. Flávio K. Miyazawa

| | |
|---|---|
| **Aluno** | Antonio Erick Freitas Ferreira |
| **RA** | 322980 |

---

## Sumário

1. [Resumo](#1-resumo)
2. [Conteúdo da entrega](#2-conteúdo-da-entrega)
3. [Versões usadas](#3-versões-usadas)
4. [Como compilar](#4-como-compilar)
5. [Como executar](#5-como-executar)
6. [O algoritmo](#6-o-algoritmo)
7. [Métodos de pricing](#7-métodos-de-pricing)
8. [Testes realizados](#8-testes-realizados)

---

## 1. Resumo

Algoritmo **exato de branch-and-price**, em C++, para o Bin Packing com Classes de Conflito, implementado a partir do código fornecido:

- **formulação** por conjuntos: uma variável binária `x_B` para cada recipiente válido `B`;
- **geração de colunas** com pricing **heurístico primeiro** e **exato** (branch-and-bound combinatório) somente quando a heurística não encontra coluna;
- **branching de Ryan–Foster**, com cada nó tratado como uma instância reduzida de grupos de itens (Lema 9);
- **limitante de Farley** a cada pricing exato;
- o **Gurobi** é usado apenas como solver de **PL** no branch-and-price; a árvore, o branching e a geração de colunas foram implementados. A única exceção é a heurística opcional de arredondamento (Seção 10.6), que é um PLI.

---

## 2. Conteúdo da entrega

```
Entregavel-Antonio-Erick/
├── README.md
├── codigo/                    fontes em C++ e Makefile
├── testes/                    instâncias, scripts e resultados
└── ia/                        conversas completas com ferramentas de IA
```

### `codigo/`

| Arquivo | Origem | Descrição |
|---|---|---|
| `main.cpp` | fornecido | lê a entrada, chama o solver, verifica a solução e grava a saída |
| `binpacking.h` | fornecido | classe `BinPackingData` (instância + melhor solução) |
| `binpacksolver.h` / `.cpp` | fornecido, **alterado** | `SolveBinPacking()`: roda a heurística FFD aleatorizada fornecida e, em seguida, o branch-and-price |
| `branchandprice.h` / `.cpp` | **novo** | o algoritmo branch-and-price |
| `Makefile` | fornecido, **alterado** | compilação com o Gurobi (caminho configurável) |

### `testes/`

| Arquivo | Descrição |
|---|---|
| `instancias/` | 19 instâncias: o exemplo do enunciado, casos de borda, pequenas, médias e grandes |
| `gerador.py` | gerador de instâncias aleatórias |
| `modelo_compacto.py` | formulação compacta (atribuição item–recipiente) usada **somente para conferir o ótimo** com o `gurobi_cl` |
| `rodar_testes.sh` | roda o `binpack` em todas as instâncias de `instancias/` |
| `validar_aleatorias.sh` | gera 70 instâncias pequenas e compara com o ótimo |
| `resultados_instancias.txt` | saída de `rodar_testes.sh 30` |
| `resultados_validacao.txt` | saída de `validar_aleatorias.sh` |

### `ia/`

Conversas completas com ferramentas de IA (prompts e respostas), em ordem cronológica. Ver `ia/LEIA-ME.txt`.

---

## 3. Versões usadas

| Componente | Versão |
|---|---|
| Sistema | macOS 27 (Apple Silicon, arm64) |
| Compilador | Apple clang 21.0.0 (chamado como `g++`), `-std=c++17 -O2` |
| Gurobi | 13.0.3 — **API em C** (`gurobi_c.h`, `libgurobi130`) |
| Python | 3.9 (apenas para os scripts de teste) |

---

## 4. Como compilar

```bash
cd codigo
make
```

**Caminho do Gurobi.** É a variável `GUROBI_HOME`, no início do `Makefile`: o diretório que contém `include/` e `lib/`. Se a variável de ambiente `GUROBI_HOME` estiver definida, ela é usada. Também pode ser passada na linha de comando:

```bash
make GUROBI_HOME=/opt/gurobi1301/linux64
```

**Biblioteca.** O nome da biblioteca (`libgurobiXYZ.so` ou `.dylib`) é detectado automaticamente em `$(GUROBI_HOME)/lib`. Para fixá-lo, use `make GUROBI_LIB=gurobi130`. Só a biblioteca em C do Gurobi é usada; não é preciso a `libgurobi_c++.a`.

---

## 5. Como executar

```bash
./binpack -f <entrada> -o <saida> -t <segundos> [-r <semente>]
```

| Parâmetro | Significado |
|---|---|
| `-f <arquivo>` | arquivo de entrada com a instância |
| `-o <arquivo>` | arquivo de saída, onde a melhor solução é gravada |
| `-t <segundos>` | tempo máximo T, em segundos (tempo real) |
| `-r <semente>` | semente do gerador de números aleatórios (opcional; padrão 1) |

Exemplo:

```bash
./binpack -f ../testes/instancias/exemplo.txt -o saida.txt -t 60
```

O programa:

- termina em no máximo T segundos e grava a melhor solução viável e o melhor limitante inferior provado, no formato da Seção 9.3;
- se a árvore for esgotada, a solução é ótima e o limitante é igual ao seu valor;
- imprime o log na saída padrão: incumbentes, limitante da raiz e progresso da árvore a cada segundo.

### Testes

Depois de compilar, a partir da pasta da entrega:

```bash
testes/rodar_testes.sh 30          # todas as instâncias de testes/instancias
testes/validar_aleatorias.sh       # 70 instâncias aleatórias x 2 modos
```

Os scripts usam o `gurobi_cl` para obter o ótimo das instâncias pequenas.

> **Variável só para testes:** `BP_SEM_HEURISTICAS=1` desliga o arredondamento do PL e o PLI sobre as colunas, e a FFD faz uma única rodada. Assim a incumbente só pode vir de soluções inteiras do PL, o que serve para testar a árvore de Ryan–Foster.

---

## 6. O algoritmo

### 6.1 Formulação e problema mestre

Uma variável `x_B` para cada recipiente válido `B` (formulação (M) da Seção 10.3). A relaxação linear do problema mestre restrito (PMR) é resolvida pelo Gurobi como PL, com variáveis contínuas `x_B ≥ 0`.

- **Banco global de colunas.** Todas as colunas geradas são guardadas uma única vez, como o conjunto ordenado de itens **originais** que contêm.
- **Colunas iniciais.** `{i}` para cada item, mais os recipientes da solução da heurística FFD aleatorizada fornecida. Essa solução também é a incumbente inicial, e a heurística usa no máximo 10% de T.

### 6.2 Cada nó como uma instância reduzida (Lema 9)

Um nó guarda apenas suas decisões: os pares "juntos" (`T`) e os pares "separados" (`D`). Ao processá-lo, monta-se a instância `I_N`:

- **grupos** = componentes conexas de `(I, T)`, calculadas com union-find, com tamanho `s(G)`;
- dois grupos **conflitam** se há itens deles numa classe comum ou num par de `D`;
- se algum grupo tem `s(G) > C`, ou contém dois itens em conflito, o nó é **podado**.

O PMR do nó tem uma restrição por grupo e começa com:

- a coluna `{G}` de cada grupo, de modo que ele é sempre viável sem variáveis artificiais;
- todas as colunas **admissíveis** do banco: as que contêm cada grupo inteiro ou nenhum item dele, e não têm dois grupos em conflito.

### 6.3 Geração de colunas

A cada iteração:

1. o Gurobi resolve o PL do PMR e fornece os duais `u_G`;
2. roda o **pricing heurístico** e adiciona as colunas com custo reduzido negativo;
3. **somente se a heurística não encontrar nenhuma**, roda o **pricing exato**;
4. a geração de colunas termina quando o pricing exato **certifica** que não há coluna de custo reduzido negativo (`α* ≤ 1`).

### 6.4 Limitantes inferiores

- **Farley (Lema 6(b)).** Depois de cada pricing exato, o limitante do nó é `⌈ z_PMR / α* − 10⁻⁶ ⌉`, com `α* = max(1, valor ótimo do pricing)`. Quando `α* ≤ 1`, ele vale `⌈ z_LP − 10⁻⁶ ⌉` (Lema 6(c)).
- O limitante do nó só cresce, e o nó é podado assim que ele atinge o valor da incumbente, mesmo antes de a geração de colunas terminar.
- O filho herda o limitante do pai.
- **Limitante global gravado:** o menor limitante entre os nós abertos (ou o valor da incumbente, se a árvore foi esgotada), nunca menor que o limitante inicial `max(⌈s(I)/C⌉, maxₜ |Sₜ|)`.

### 6.5 Branching de Ryan–Foster

Se a solução do PL, após a convergência, é **inteira**, ela é ótima para o nó: a incumbente é atualizada e o nó é podado. Caso contrário, calcula-se

```
φ_GH = soma de x_B das colunas que contêm os grupos G e H
```

e escolhe-se o par com `φ` fracionário **mais próximo de 1/2** (empate: maior `s(G) + s(H)`). Os filhos são:

| Filho | Efeito |
|---|---|
| **juntos** | os dois grupos são fundidos (criado só se o grupo resultante for válido) |
| **separados** | os dois grupos passam a conflitar |

As colunas incompatíveis saem do PMR automaticamente: cada nó só recebe as colunas admissíveis do banco, e o pricing trabalha sobre os grupos e conflitos do nó.

### 6.6 Ordem de exploração

**Melhor limitante primeiro**, com uma fila de prioridade pelo limitante do nó. Em caso de empate, o nó mais profundo vai primeiro e, entre irmãos, o filho "juntos" vai primeiro. Assim o algoritmo "mergulha" até encontrar soluções sem perder o limitante global.

### 6.7 Heurísticas primais

- **Arredondamento do PL, em todo nó.** As colunas com maior `x_B` são escolhidas enquanto forem disjuntas, e os grupos restantes são empacotados por First Fit Decreasing, respeitando capacidade e conflitos.
- **PLI sobre as colunas (opcional, Seção 10.6).** O Gurobi resolve o PLI (M) restrito a todas as colunas do banco, que são todas recipientes válidos do problema original. Usa limite de tempo `max(1 s, 5% de T)`, sempre dentro do tempo restante, e parte da incumbente. Roda após a raiz e, depois, a cada 200 nós se o banco cresceu mais de 10%. O valor serve **apenas como limitante superior**.

Toda solução nova é verificada com `CheckSolution` antes de ser aceita.

### 6.8 Controle de tempo

O tempo é medido em tempo real a partir do início de `SolveBinPacking`. Cada PL recebe o tempo restante como `TimeLimit` do Gurobi, e o pricing exato confere o tempo periodicamente. Quando o tempo acaba, o nó em processamento volta para a fila com o limitante já provado, e o programa grava a melhor solução e o limitante global.

---

## 7. Métodos de pricing

O pricing resolve a **mochila com conflitos** sobre os grupos do nó: maximizar `u(B)` com `s(B) ≤ C` e sem dois grupos em conflito. Grupos com `u_G ≤ 0` são ignorados. Uma coluna é adicionada se `u(B) > 1 + 10⁻⁶`.

### 7.1 Heurístico (sempre primeiro)

| Construção | Ordem dos grupos |
|---|---|
| Guloso por razão | decrescente de `u_G / s(G)` |
| Guloso por valor | decrescente de `u_G` |
| Guloso com semente | força cada um dos 30 grupos de maior `u_G` e completa por razão |
| Guloso aleatorizado (10×) | razão `u_G / s(G)` multiplicada por um fator uniforme em [0,7; 1,3] |

Cada solução passa por uma **busca local** (inserções e trocas 1-1 que aumentam `u(B)`). As até **20 melhores colunas distintas** com custo reduzido negativo entram no PMR.

### 7.2 Exato (somente se a heurística não encontrou nenhuma coluna)

**Branch-and-bound combinatório em profundidade**, sem uso do Gurobi:

- os grupos são ordenados por `u_G / s(G)`;
- em cada nó da busca a decisão é "qual o próximo grupo do recipiente", e grupos em conflito com os já escolhidos ficam **bloqueados**;
- **limitante superior:** mochila fracionária (Dantzig) sobre os grupos ainda compatíveis;
- devolve o valor ótimo exato `α* = max(1, max_B u(B))`, usado no limitante de Farley, e as colunas melhorantes encontradas (até 20).

---

## 8. Testes realizados

### 8.1 Validação contra o ótimo (`validar_aleatorias.sh`)

70 instâncias aleatórias pequenas (n de 10 a 27), cada uma rodada **com e sem** as heurísticas primais:

| Execuções | Valor e limitante iguais ao ótimo | Maior árvore (sem heurísticas) |
|---|---|---|
| 140 | **140 / 140** | 17 nós |

O ótimo de referência vem da formulação compacta resolvida pelo `gurobi_cl`. Detalhes em `testes/resultados_validacao.txt`.

### 8.2 Instâncias de `testes/instancias` (`rodar_testes.sh 30`)

| Instância | n | Valor | Limitante | Tempo | Situação |
|---|---:|---:|---:|---:|---|
| exemplo do enunciado | 8 | 4 | 4 | 0,02 s | ótimo |
| casos de borda (5) | 1 a 6 | — | — | ≤ 0,05 s | ótimos |
| pequenas (8) | 15 a 27 | — | — | ≤ 0,04 s | ótimos (conferidos) |
| `media_densa_l` (densidade ≈ 0,2) | 120 | 12 | 12 | 2,8 s | ótimo |
| `media_densa_m` (densidade ≈ 0,2) | 200 | 16 | 16 | 8,4 s | ótimo |
| `grande_e` | 250 | 75 | 75 | 2,2 s | ótimo |
| `grande_q` | 500 | 124 | 124 | 27,0 s | ótimo |
| `dificil_densa_n` (densidade ≈ 0,5) | 100 | 13 | 11 | 30 s | não resolvida |

Os casos de borda cobrem n = 1, k = 0, uma classe com todos os itens, itens de tamanho C e itens repetidos numa classe.

`dificil_densa_n` não fecha em 30 s. Para comparação, a formulação compacta no Gurobi também não fecha essa instância em 60 s (valor 13, limitante 10).

### 8.3 Limite de tempo

Com T = 0, 1, 3, 20 e 30 s, o programa terminou dentro de T, mais alguns milissegundos para gravar a saída.
