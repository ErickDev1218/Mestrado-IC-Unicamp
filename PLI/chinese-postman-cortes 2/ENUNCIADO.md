# Enunciado — Chinese Postman por cortes T

Considere um grafo não direcionado, conexo, com custos não negativos nas
arestas. O problema do carteiro chinês consiste em encontrar um passeio fechado
de custo mínimo que percorra todas as arestas do grafo ao menos uma vez.

Um grafo conexo admite um circuito euleriano se, e somente se, todos os seus
vértices possuem grau par. Portanto, para obter o passeio procurado, é
necessário duplicar algumas arestas de custo mínimo até que todos os graus se
tornem pares.

## Formulação

Seja `T` o conjunto dos vértices de grau ímpar no grafo original. Para cada
aresta `e`, a variável `x[e]` representa o número de cópias adicionais de `e`.
O custo adicional deve ser minimizado:

\[
\min \sum_{e\in E} c_e x_e.
\]

Uma formulação por cortes para o problema de `T`-join é dada por:

\[
x(\delta(S)) \geq 1
\quad \text{para todo } S\subseteq V \text{ tal que } |S\cap T| \text{ é ímpar},
\]

\[
x_e \geq 0 \quad \text{para toda aresta } e.
\]

O poliedro definido por essas desigualdades é inteiro. Assim, o programa
fornecido resolve a relaxação linear e adiciona cortes T-ímpares até que não
reste nenhuma desigualdade violada.

## Separação esperada

Não se deve enumerar subconjuntos de vértices como método de separação. A
rotina deve encontrar um corte T-ímpar de valor mínimo usando uma árvore de
Gomory–Hu, construída com capacidades iguais aos valores atuais `data.fracX`.

Para cada aresta `(u, predNode(u))` da árvore, `minCutMap` fornece um lado `S`
do corte correspondente. Se a quantidade de vértices de `T` em `S` for ímpar
e `predValue(u) < 1`, esse corte deve ser retornado. A propriedade de cortes
T-ímpares mínimos garante que é suficiente examinar as arestas da árvore.

O enumerador presente no código é somente um verificador para instâncias com
até 22 vértices; ele não é a implementação solicitada.

## Objetivo da atividade

Implementar a rotina:

```cpp
bool FindViolatedTCut(CPP_Data& data, NodeBoolMap& cutmap)
```

A rotina recebe a solução atual da relaxação em `data.fracX`. Ela deve procurar
um subconjunto `S` para o qual:

1. `|S ∩ T|` seja ímpar;
2. `x(δ(S)) < 1`.

Quando encontrar tal conjunto, deve marcar `cutmap[v] = true` exatamente para
os vértices de `S` e retornar `true`. Caso não exista corte violado, deve
retornar `false`.

Somente o trecho delimitado pelos marcadores `INÍCIO DA SEÇÃO A SER
MODIFICADA` e `FIM DA SEÇÃO A SER MODIFICADA` deve ser alterado.

Como referência teórica, consulte Letchford, Reinelt e Theis, *Odd Minimum
Cut-Sets and b-Matchings Revisited* (2008), especialmente a discussão de
cortes mínimos ímpares e árvores de Gomory–Hu.

As referências completas e a relação entre o artigo e esta atividade estão em
[REFERENCIAS.md](REFERENCIAS.md).

## Entrada e saída

As instâncias usam o formato `.gr`. Cada uma contém a tabela de vértices com
nomes e coordenadas, seguida da tabela de arestas com a coluna `weight`.

O programa fornecido lê a instância, constrói o modelo, executa o ciclo de
separação e imprime um relatório de verificação ao término. O relatório
informa o número de cortes adicionados, o custo, as duplicações positivas, a
integralidade e a paridade final. Em terminais compatíveis, os estados são
destacados em cores; `--no-color` produz uma saída adequada para qualquer
terminal ou arquivo de log.

## Verificação

Para instâncias com até 22 vértices, o código fornecido enumera cortes ao final
da execução. Se a rotina retornar `false` quando ainda houver um T-cut violado,
o programa apresenta um conjunto testemunha e termina com erro.

As instâncias em `instances/` devem ser usadas para desenvolvimento e testes.
O comando com `--view` produz uma representação gráfica da solução.
