# Prática: Chinese Postman por cortes T

Esta prática considera o problema do carteiro chinês não direcionado. A
formulação, a criação do modelo e o ciclo de geração de cortes são fornecidos.
A atividade consiste em implementar a rotina `FindViolatedTCut`.

O enunciado completo está em [ENUNCIADO.md](ENUNCIADO.md).
As referências para a implementação estão em [REFERENCIAS.md](REFERENCIAS.md).

## Compilação

É necessário ter CMake, um compilador C++ e Gurobi com licença acadêmica.
LEMON já está incluído e é compilado automaticamente. Graphviz (`neato`) é
necessário apenas para a visualização.

### macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

O CMake procura Gurobi em `/Library/gurobi*/macos_universal2`. Se estiver em
outro local:

```bash
cmake -S . -B build -DGUROBI_HOME=/caminho/para/gurobi/macos_universal2
```

### Linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

O CMake procura Gurobi em `/opt/gurobi*/linux64`. Se necessário:

```bash
cmake -S . -B build -DGUROBI_HOME=/caminho/para/gurobi/linux64
```

### Windows

No PowerShell, com o compilador C++ instalado:

```powershell
cmake -S . -B build -DGUROBI_HOME=C:/gurobi1302/win64
cmake --build build --config Release
```

Altere o valor de `GUROBI_HOME` se Gurobi estiver em outra pasta.

## Executar

### macOS e Linux

```bash
./build/bin/ex_chinese_postman_cuts instances/cpp_triangle_tail.gr
./build/bin/ex_chinese_postman_cuts instances/cpp_city_blocks.gr --view
```

### Windows

```powershell
.\build\bin\ex_chinese_postman_cuts.exe instances\cpp_triangle_tail.gr
```

`--view` gera um PDF: vértices ímpares aparecem em vermelho e arestas
duplicadas aparecem em azul, com sua multiplicidade.

Ao término, o programa também imprime um relatório de verificação: tamanho da
instância, número de iterações e de T-cuts, custo, duplicações, integralidade
e paridade final. Em instâncias com até 22 vértices, a ausência de T-cuts
violados também é confirmada por enumeração exaustiva; nas demais, pelo
separador implementado.

Terminais interativos em macOS, Linux e Windows 10/11 recentes exibem os
estados `OK` e `FALHOU` em verde e vermelho. A saída é automaticamente sem
cores quando redirecionada. Use `--no-color` para desativá-las explicitamente:

```bash
./build/bin/ex_chinese_postman_cuts instances/cpp_city_blocks.gr --no-color
```

Use `--quiet` para ocultar o log do Gurobi e as mensagens de cada corte,
mantendo somente o relatório final. Essa é a opção usada pelos testes.

## Verificação do conjunto de instâncias

O CMake registra um único verificador de lote. Ele localiza automaticamente
todas as instâncias `.gr` em `instances/` e `instances/generated/` e imprime
uma linha resumida para cada arquivo. Após a compilação, execute em macOS,
Linux ou Windows:

```bash
ctest --test-dir build -L chinese-postman --output-on-failure
```

Para ver as linhas do lote, use o modo verboso:

```bash
ctest --test-dir build -L chinese-postman -V
```

O lote chama o executável com `--quiet --no-color`, portanto a saída é legível
tanto no Terminal/PowerShell quanto em registros de integração contínua. O
checker falha se qualquer instância produzir um corte inválido, se o
verificador exaustivo encontrar um corte omitido em instâncias pequenas, ou se
o modelo não produzir uma solução válida.

## Atividade

Edite somente:

```text
src/ex_chinese_postman_cuts.cpp
```

Complete a função:

```cpp
bool FindViolatedTCut(CPP_Data& data, NodeBoolMap& cutmap)
```

Ela está entre os marcadores `INÍCIO DA SEÇÃO A SER MODIFICADA` e `FIM DA
SEÇÃO A SER MODIFICADA`.

Ela deve marcar em `cutmap` um conjunto `S` com número ímpar de vértices em
`T` e com `x(delta(S)) < 1`, retornando `true`. Quando não encontrar um corte
violado, retorne `false`.

O código fornecido lê a instância, cria e resolve o modelo, adiciona os cortes
e valida a resposta da rotina de separação.

## Exemplos de separação de cortes

Os exemplos a seguir estão em `vendor/optimization_v3/src/`:

- `ex_tsp.cpp`: geração iterativa de restrições de eliminação de subtours;
  observe o uso de `GomoryHu`, `minCutMap` e `model.addConstr`.
- `ex_fractional_tsp.cpp`: a mesma ideia aplicada à relaxação linear, com
  valores fracionários nas arestas.
- `ex_cvrp.cpp`: separação de desigualdades de capacidade para roteamento.
- `ex_steiner_undirected.cpp`: cortes de conectividade em um problema de rede.

Em `src/ex_chinese_postman_cuts.cpp`, a estrutura do modelo e o ciclo
resolver–separar–adicionar já seguem esse mesmo padrão. A única diferença é o
critério para identificar um corte T-ímpar violado.

A rotina de comb/2-matching em `ex_tsp.cpp` contém a implementação associada
ao algoritmo de 2008 para desigualdades blossom. Ela é material de consulta:
para esta atividade, a rotina a implementar é o separador de T-cuts indicado
no enunciado e nos comentários da seção modificável.

Para compilar e executar os exemplos de TSP:

```bash
cmake --build build --target reference_tsp --config Release
./build/bin/reference_tsp vendor/optimization_v3/instances/k_berlin52.gr

cmake --build build --target reference_fractional_tsp --config Release
./build/bin/reference_fractional_tsp vendor/optimization_v3/instances/k_berlin52.gr
```

No Windows, substitua `./build/bin/nome` por `./build/bin/nome.exe` no
PowerShell. Os executáveis de CVRP e Steiner podem ser compilados com os alvos
`reference_cvrp` e `reference_steiner`; consulte a mensagem de uso de cada
executável para selecionar a instância adequada.

Quando um exemplo chama `GraphAttributes::View()`, Graphviz gera o arquivo
`.viewgraphtempname.pdf` no diretório em que o comando foi executado e tenta
abri-lo automaticamente. Caso o visor não seja aberto, esse é o PDF a consultar.
No programa desta prática, use a opção `--view` para produzir a mesma saída.

## Instâncias

O conjunto contém 20 instâncias no formato `.gr`, organizadas por progressão
em [instances/README.md](instances/README.md). As primeiras servem para
depuração e verificação exaustiva; as últimas exigem a separação polinomial.

Entre elas estão:

- `cpp_triangle_tail.gr`: exemplo pequeno;
- `cpp_city_blocks.gr`: rede em grade;
- `cpp_flower_routes.gr`: rede radial;
- `cpp_parallel_routes.gr`: contém arestas paralelas;
- `generated/random_n60_s20260901.gr`: 60 vértices e 159 arestas;
- `generated/random_n120_s20260902.gr`: 120 vértices e 379 arestas;
- `generated/random_n250_s20260903.gr`: 250 vértices e 899 arestas.

As três últimas instâncias são adequadas para avaliação de desempenho. Em
particular, não se deve usar a enumeração de subconjuntos para separá-las.
Comece pela instância de 60 vértices e use as de 120 e 250 vértices apenas com
o separador polinomial solicitado no enunciado.

## Exemplos de saída

As saídas de referência para as instâncias maiores estão em `examples/saida/`.
Elas foram produzidas durante a preparação do material e servem somente para
conferência visual: vértices ímpares estão em vermelho e arestas duplicadas em
azul. Os arquivos `solucao.pdf` correspondem, respectivamente, às instâncias
de 60 e 120 vértices.

- `examples/saida/random_n60_s20260901/solucao.pdf`;
- `examples/saida/random_n120_s20260902/solucao.pdf`.

Um exemplo textual completo do relatório está em
`examples/saida/relatorio_triangle_tail.txt`.

Para produzir uma visualização a partir da sua implementação, execute, por
exemplo:

```bash
./build/bin/ex_chinese_postman_cuts instances/generated/random_n60_s20260901.gr --view
```

## Gerar instâncias

```bash
./build/bin/generate_cpp_instance 18 16 30 2026 instances/generated/random_n18_s2026.gr
```

O gerador produz um grafo conexo, com coordenadas para visualização. Parâmetros:
`N` é o número de vértices, `EXTRA` o número de arestas além da árvore inicial,
`MAX_WEIGHT` o maior custo e `SEED` a semente aleatória.
