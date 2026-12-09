# Bin Packing com Classes de Conflito — Branch-and-Price

Programação Linear Inteira · IC/Unicamp · 2º semestre de 2026 · Projeto 2

**Aluno:** Antonio Erick Freitas Ferreira · **RA:** 322980

Algoritmo exato de **branch-and-price** com geração de colunas (pricing heurístico e exato),
limitante de Farley e branching de **Ryan–Foster**, implementado em C++ sobre o código
fornecido, usando o Gurobi apenas como solver de PL (e de programas inteiros só no
pricing exato e na heurística de arredondamento, como permite o enunciado).

---

## Estrutura

| pasta / arquivo | conteúdo |
|---|---|
| `codigo/` | fontes em C++ e `Makefile` |
| `testes/` | instâncias de teste e scripts de geração e verificação |
| `ia/` | conversas completas com ferramentas de IA, em ordem cronológica |
| `README.md` | este arquivo |

## Versões usadas

| componente | versão |
|---|---|
| Gurobi | 13.0.3 (API C++; biblioteca `gurobi130`) |
| Compilador | Apple clang 21.0.0 (chamado como `g++`), `-std=c++17 -O2` |
| Sistema | macOS 27.0.1 (Apple M4) |
| Scripts de teste | Python 3.9.6 (apenas biblioteca padrão) |

## Como compilar

```bash
cd codigo
make
```

O caminho de instalação do Gurobi é configurável no início do `Makefile`, por duas
variáveis:

| variável | significado | valor padrão |
|---|---|---|
| `GUROBI_HOME` | diretório da instalação (o que contém `include/` e `lib/`) | a variável de ambiente `GUROBI_HOME`, se existir; senão, a instalação mais recente em `/Library/gurobi*/macos_universal2` |
| `GUROBI_LIB` | nome da biblioteca (`gurobi130` para o Gurobi 13.0.x, `gurobi120` para o 12.0.x, ...) | deduzido de `$(GUROBI_HOME)/lib` |

Na instalação padrão do Gurobi no macOS, basta `make`. Para outro caminho, edite o início
do `Makefile` ou passe as variáveis na linha de comando:

```bash
make GUROBI_HOME=/Library/gurobi1303/macos_universal2 GUROBI_LIB=gurobi130
```

`make clean` remove o executável.

## Como executar

```bash
./binpack -f <entrada> -o <saida> -t <segundos> [-r <semente>]
./binpack -f instancias/exemplo.txt -o saida.txt -t 60
```

| parâmetro | significado |
|---|---|
| `-f <arquivo>` | arquivo de entrada com a instância |
| `-o <arquivo>` | arquivo de saída, onde a melhor solução é gravada |
| `-t <segundos>` | tempo máximo `T`, em segundos (tempo real) |
| `-r <semente>` | semente do gerador de números aleatórios (opcional; padrão 1), usada pela heurística fornecida |

A saída segue o formato da Seção 9.3 do enunciado. O programa imprime no terminal o
andamento (geração de colunas da raiz, novas incumbentes, progresso da árvore) e um
resumo final (nós, colunas, chamadas ao pricing exato, arredondamento).

---

## O algoritmo

```
heurística FFD fornecida ──► incumbente inicial + colunas iniciais ({i} de cada item + recipientes da heurística)
        │
        ▼
árvore (menor limitante primeiro; empate: nó mais profundo; filho "juntos" antes)
  para cada nó:
   a. grupos = componentes de (I, T); grupo inválido ──► poda (Lema 9a)
   b. PMR do nó = colunas admissíveis do banco global (+ colunas {G} de cada grupo)
   c. geração de colunas: H1 ──► H2 ──► exato (só se a heurística falhar) + Farley
   d. arredondamento (na raiz e a cada 50 nós)
   e. ⌈limitante⌉ ≥ incumbente ──► poda
   f. PL inteiro ──► incumbente, poda
   g. senão: par de grupos com φ mais próximo de ½ ──► filhos "juntos" e "separados"
        │
        ▼
grava a melhor solução e o menor limitante entre os nós abertos
```

### Organização do código (`codigo/`)

| arquivo | conteúdo |
|---|---|
| `main.cpp`, `binpacking.h`, `binpacksolver.h` | fornecidos, **sem alteração** |
| `binpacksolver.cpp` | heurística fornecida (mantida) + chamada do branch-and-price |
| `bnp.h/.cpp` | árvore: nós, grupos (union-find), admissibilidade, geração de colunas, Ryan–Foster |
| `mestre.h/.cpp` | Problema Mestre Restrito (PL no Gurobi) |
| `colunas.h/.cpp` | banco global de colunas (uma única coluna por conjunto de itens) |
| `pricing.h/.cpp` | mochila com conflitos genérica + heurísticas de pricing H1 e H2 |
| `pricing_exato.h/.cpp` | pricing exato (programa inteiro no Gurobi) |
| `arredondamento.h/.cpp` | heurística de arredondamento (opcional, Seção 10.6) |

### Problema mestre

- Restrições de **igualdade**, como em (M): `Σ_{B∋i} x_B = 1`. Como toda coluna é não
  vazia e tem coeficientes 1, `x_B ≤ 1` já é implicado, e o limite superior é infinito.
- **Um único modelo do Gurobi para a árvore inteira**, espelhando o banco global de
  colunas (a variável `x_c` é a coluna `c` do banco). Em cada nó, as colunas não
  admissíveis recebem `UB = 0` e as demais `UB = ∞`. Trocar de nó só altera limites, e o
  Gurobi reaproveita a base anterior (*warm start*).
- Colunas iniciais: `{i}` de cada item (garantem a viabilidade) e os recipientes da
  heurística.

## Métodos de pricing

O pricing é uma **mochila com conflitos**: `α* = max u(B)` sobre recipientes válidos; existe
coluna de custo reduzido negativo se e somente se `α* > 1`. Ele foi escrito de forma
**genérica**, sobre "elementos": no nó raiz os elementos são os itens; nos nós da árvore são
os **grupos** (Lema 9b), com valor `u(G)`, peso `s(G)` e conflitos herdados.

- Elementos com dual `≤ 0` são ignorados (nunca ajudam).
- Uma coluna é aceita se `u(B) > 1 + 10⁻⁶` (a tolerância evita laços por ruído numérico).
- **Uma coluna por iteração** (a melhor encontrada).

Os métodos são aplicados **em cascata**: só se passa ao seguinte se o anterior não encontrar
coluna.

| nível | método | custo |
|---|---|---|
| **H1** | guloso por `u_i/s_i` decrescente (regra de Dantzig), respeitando capacidade e conflitos | `O(n log n)` |
| **H2** | guloso multi-início: para cada elemento `j` com `u_j > 0`, começa com `B = {j}` e completa com o guloso; fica a melhor | `O(n²)` |
| **Exato** | programa inteiro no Gurobi (ver abaixo) | exponencial no pior caso |

**Pricing exato** (`pricing_exato.h`):

```
max Σ u_e y_e   s.a.  Σ s_e y_e ≤ C
                      Σ_{e∈K} y_e ≤ 1     para cada classe de conflito K   (uma restrição de clique)
                      y_e + y_f ≤ 1       para cada par "separado" do branching
                      y_e ∈ {0,1}
```

- Cada classe vira **uma** restrição de clique, mais forte na relaxação linear que uma
  restrição por par (por exemplo, `y_a = y_b = y_c = ½` satisfaz as três arestas de uma
  classe `{a,b,c}`, mas viola a clique).
- O modelo é montado uma vez por nó; a cada chamada só mudam os coeficientes da função
  objetivo (as duais).
- `MIPGap = 0` e `MIPGapAbs = 10⁻⁷`, para obter `α*` exato. Os certificados usam o
  **limitante** do Gurobi (`ObjBound ≥ α*`), nunca o valor da solução.

## Limitante inferior

A geração de colunas de cada nó vai até o pricing exato não encontrar coluna de custo
reduzido negativo (Seção 10.7b); então `z_PMR = z_LP` (Lema 6c). Além disso, a cada
chamada do pricing exato calcula-se o **limitante de Farley** (Lema 6b):
`z_LP ≥ z_PMR / max(1, α)`, com `α = ObjBound`. Ele é usado para:

1. **limitante quando o tempo acaba** no meio da geração de colunas (Seção 10.4);
2. **poda**: se `⌈Farley⌉ ≥ incumbente`, o nó é podado sem terminar a geração de colunas
   (Seção 10.5).

Uma terceira possibilidade, a **parada antecipada** (parar a geração de colunas e ramificar
quando `⌈Farley⌉ = ⌈z_PMR⌉`, pois o teto de `z_LP` já está determinado), é correta, mas foi
deixada **desligada** para seguir o texto da Seção 10.7(b). Ela fica disponível para
experimentos na constante `PARADA_ANTECIPADA_FARLEY` (`bnp.cpp`), e o resumo final do
programa informa em quantos nós ela teria ocorrido.

Arredondamento: `⌈z − 10⁻⁶⌉`. O valor do PMR **nunca** é usado como limitante sem a
certificação do exato.

O limitante gravado é o **menor entre os nós abertos** (igual à incumbente se a árvore
foi esgotada), nunca menor que o limitante trivial `max{⌈s(I)/C⌉, max_t |S_t|}`.

## Branching de Ryan–Foster

- **Nós:** cada nó guarda as listas completas de pares "juntos" (`T`) e "separados" (`D`).
- **Grupos:** componentes conexas de `(I, T)`, por *union-find*. Um grupo inválido
  (`s(G) > C`, dois itens de uma mesma classe, ou um par de `D` dentro dele) poda o nó
  (Lema 9a).
- **Admissibilidade:** uma coluna do banco é admissível no nó se contém cada grupo inteiro
  ou nenhum item dele, e nenhum par de `D`. As colunas `{G}` de cada grupo garantem a
  viabilidade do PMR do nó (sem variáveis artificiais).
- **Pricing do nó:** mochila com conflitos sobre os grupos. Cada classe vira uma clique
  sobre os grupos que a tocam; cada par de `D` vira uma aresta.
- **Escolha do par:** `φ_GG' = Σ_{B ⊇ G∪G'} x_B` sobre pares de **grupos**; escolhe-se o
  fracionário mais próximo de ½.
- **Exploração:** menor limitante primeiro; empate: nó mais profundo; entre irmãos, o
  filho "juntos" primeiro. Com gap 1 (o caso mais comum), todos os nós abertos empatam no
  limitante, e a busca se comporta como uma busca em profundidade que "mergulha" até uma
  solução inteira.

## Heurística de arredondamento (opcional, Seção 10.6)

Programa inteiro de **cobertura** (`Σ_{B∋i} x_B ≥ 1`) sobre **todas** as colunas do banco
(todas são recipientes válidos do problema original, mesmo as proibidas pelo branching no
nó corrente).

- **Reparo:** um item repetido é retirado de todos os recipientes menos um (subconjunto de
  recipiente válido continua válido); recipientes vazios são descartados. A solução passa
  por `CheckSolution` antes de virar incumbente. **Nunca é usada como limitante.**
- `Cutoff = incumbente − 0,5` (só interessam soluções melhores) e
  `BestObjStop = limitante global` (uma solução com esse valor é ótima).
- Roda na raiz e a cada 50 nós processados, enquanto houver gap, com 5% de `T` por chamada
  (entre 0,2 s e 10 s) e no máximo 20% de `T` no total.

## Controle de tempo

- O relógio (tempo real) começa em `SolveBinPacking`.
- A heurística checa o tempo a cada rodada (sempre roda ao menos uma); o branch-and-price
  nem inicia o Gurobi se o tempo já acabou.
- O PL do PMR, o pricing exato e o arredondamento recebem `TimeLimit` limitado pelo tempo
  restante; a árvore e a geração de colunas checam o relógio a cada nó e a cada iteração.
- Se o tempo acaba no meio de um nó, ele volta à fila com o limitante
  `max(limitante do pai, melhor Farley)`.

Medido com `testes/testar_tempo.py` (`T` de 0 a 3 s): o programa termina em no máximo
`T + 0,05 s` (início do processo e gravação da saída), com o limitante sempre válido.
No macOS, a primeira execução logo após compilar pode levar cerca de 0,3 s a mais
(verificação do executável e carga da biblioteca do Gurobi), antes de o programa começar.

---

## Testes (`testes/`)

Os scripts em Python usam **só a biblioteca padrão**. Os de verificação
(`forca_bruta.py`, `pl_completo.py` e `verificar_saida.py`) **não usam nada do código em
C++**: servem para conferir o solver de forma independente. O `testar_tempo.py` executa o
`binpack` e confere cada saída com o `verificar_saida.py`.

| script | função |
|---|---|
| `instancia.py` | leitura e escrita dos formatos de entrada e saída (módulo auxiliar) |
| `gerar_instancias.py` | gerador de instâncias: famílias `semconf`, `pequenas`, `grandes`, `densidade`; `--lote` gera o conjunto padrão |
| `forca_bruta.py` | OPT exato de instâncias pequenas por **dois métodos independentes** (busca em profundidade e programação dinâmica sobre subconjuntos), que se conferem |
| `pl_completo.py` | `z_LP` exato: enumera **todas** as colunas e resolve o PL com o `gurobi_cl` |
| `gerar_ramificacao.py` | instâncias em que `⌈z_LP⌉ < OPT`, que obrigam a árvore a ramificar |
| `verificar_saida.py` | verifica uma saída: formato, viabilidade, `LB ≤ valor` e, com OPT conhecido, `LB ≤ OPT ≤ valor` |
| `testar_tempo.py` | roda o `binpack` com vários `T`, mede o tempo real e verifica cada saída |
| `teste_gurobi.cpp` | teste mínimo da instalação do Gurobi (um PMR de brinquedo) |

### Instâncias (`testes/instancias/`)

| pasta | conteúdo |
|---|---|
| `pequenas/` | 60 instâncias, `n` = 6 a 12, OPT em `otimos.csv` (força bruta) |
| `medias/` | 20 instâncias, `n` = 30 e 60 |
| `grandes/` | 20 instâncias, `n` = 120 e 200 |
| `ramificacao/` | 22 instâncias com `⌈z_LP⌉ < OPT` (OPT e `z_LP` em `otimos.csv`) |

### Exemplos de uso

A partir de `testes/`, depois de compilar em `codigo/`:

```bash
python3 gerar_instancias.py --lote instancias
python3 forca_bruta.py instancias/pequenas/*.txt --csv instancias/pequenas/otimos.csv
python3 pl_completo.py instancias/pequenas/densidade50_n010_s2.txt     # requer gurobi_cl no PATH
../codigo/binpack -f instancias/ramificacao/grotzsch_n011.txt -o saida.txt -t 10
python3 verificar_saida.py instancias/ramificacao/grotzsch_n011.txt saida.txt \
        --csv instancias/ramificacao/otimos.csv
python3 testar_tempo.py --binpack ../codigo/binpack --tempos 0,1,5 \
        --csv instancias/ramificacao/otimos.csv instancias/ramificacao/*.txt
```

`gerar_instancias.py --lote` e `forca_bruta.py --csv` regeneram exatamente os arquivos
fornecidos (as sementes são fixas).

### Resultados obtidos

| conjunto | resultado |
|---|---|
| exemplo do enunciado | ótimo **provado na raiz**: `z_LP = 3,5`, `⌈3,5⌉ = 4 = OPT` |
| `pequenas/` (60) | todas com valor = limitante = OPT |
| `ramificacao/` (22) | todas resolvidas **com ramificação** (até 15 nós), valor = limitante = OPT |
| `medias/` e `grandes/` (40), `T = 20 s` | 38 com ótimo provado; as 2 restantes (`densidade50_n200_*`) provadas ótimas com `T = 120 s` |
| geração de colunas × `pl_completo.py` | `z_PMR = z_LP` em todas as instâncias com `n ≤ 30` |
| limite de tempo (`T` de 0 a 3 s) | 0 falhas; estouro máximo de 0,05 s |

**Observação (propriedade IRUP).** Em 9.000 instâncias aleatórias sorteadas, nenhuma teve
`⌈z_LP⌉ < OPT`: o PL da formulação por conjuntos é muito forte, e quase sempre
`OPT = ⌈z_LP⌉`. Por isso, na maioria das instâncias o trabalho da árvore é **encontrar** a
solução de valor `⌈z_LP⌉`, e não provar o limitante. Para testar a prova de limitantes
pela árvore, as instâncias de `ramificacao/` exploram os conflitos: com tamanhos pequenos,
o problema vira coloração de grafos, e grafos de Mycielski (como o de Grötzsch, com
`χ = 4` e `χ_f = 2,9`) têm `⌈z_LP⌉ = 3 < OPT = 4`.

---

## Uso de ferramentas de IA

O projeto foi desenvolvido com o auxílio do Claude (Anthropic), no aplicativo Claude Code,
em uma única conversa. A conversa completa, em ordem cronológica, com os prompts e as
respostas, está em `ia/`.
