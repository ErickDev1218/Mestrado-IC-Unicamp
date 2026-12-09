# Referências para a separação

## Leitura principal

A. N. Letchford, G. Reinelt e D. O. Theis. *Odd Minimum Cut-Sets and
b-Matchings Revisited*. SIAM Journal on Discrete Mathematics, 22(4),
1480–1487, 2008. DOI:
[10.1137/060664793](https://doi.org/10.1137/060664793).

Uma versão preliminar está disponível em
[arXiv:math/0607088](https://arxiv.org/abs/math/0607088).

Para esta atividade, a parte relevante é a separação de cortes mínimos com
paridade, apresentada a partir de árvores de Gomory–Hu. Não é necessário
implementar as desigualdades blossom/comb do TSP.

## Relação com a atividade

No Chinese Postman, `T` é o conjunto fixo dos vértices de grau ímpar do grafo
original. Para uma solução fracionária `x`, a separação consiste em encontrar
um corte `delta(S)` de capacidade mínima entre aqueles para os quais `|S ∩ T|`
é ímpar.

A adaptação solicitada é:

1. usar `data.fracX[e]` como capacidade da aresta `e`;
2. construir uma árvore de Gomory–Hu;
3. examinar os cortes fundamentais da árvore;
4. retornar um corte T-ímpar se seu valor for menor que um.

O arquivo `vendor/optimization_v3/src/ex_tsp.cpp` é uma referência de
implementação: sua rotina de comb/2-matching contém comentários e o uso de
`GomoryHu` e `minCutMap`. A família de desigualdades é diferente; somente o
esquema de separação por corte e paridade deve ser adaptado.

## Validação e otimização

O enumerador incluído no programa é um oráculo apenas para instâncias pequenas.
Ele permite comparar o corte encontrado pela rotina com a resposta exata. A
implementação entregue deve substituir a enumeração pela árvore de Gomory–Hu;
essa é a otimização requerida na atividade.

## Referência clássica

M. W. Padberg e M. R. Rao. *Odd Minimum Cut-Sets and b-Matchings*.
Mathematics of Operations Research, 7(1), 67–80, 1982.
