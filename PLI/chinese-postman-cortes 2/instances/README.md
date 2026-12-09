# Instâncias de teste

Todas as instâncias são conexas e reproduzíveis. A ordem abaixo sugere uma
progressão de testes. Até 22 vértices, o programa também verifica
exaustivamente a ausência de T-cuts violados ao término.

| Etapa | Instância | Vértices | Arestas | Uso sugerido |
|---:|---|---:|---:|---|
| 1 | `cpp_triangle_tail.gr` | 4 | 4 | leitura inicial |
| 2 | `cpp_city_blocks.gr` | 9 | 14 | rede em grade |
| 3 | `cpp_flower_routes.gr` | 7 | 9 | solução sem duplicações |
| 4 | `cpp_parallel_routes.gr` | 5 | 8 | arestas paralelas |
| 5 | `generated/random_n10_s17.gr` | 10 | 14 | teste aleatório pequeno |
| 6 | `generated/random_n14_s42.gr` | 14 | 21 | teste aleatório pequeno |
| 7 | `generated/random_n18_s2026.gr` | 18 | 28 | teste aleatório pequeno |
| 8 | `generated/progress_08_n22.gr` | 22 | 39 | limite da verificação exaustiva |
| 9 | `generated/progress_09_n26.gr` | 26 | 51 | primeira instância sem enumeração |
| 10 | `generated/progress_10_n30.gr` | 30 | 67 | separação por Gomory–Hu |
| 11 | `generated/progress_11_n35.gr` | 35 | 86 | separação por Gomory–Hu |
| 12 | `generated/progress_12_n40.gr` | 40 | 109 | separação por Gomory–Hu |
| 13 | `generated/progress_13_n50.gr` | 50 | 149 | separação por Gomory–Hu |
| 14 | `generated/random_n60_s20260901.gr` | 60 | 159 | visualização maior |
| 15 | `generated/progress_15_n75.gr` | 75 | 234 | teste intermediário |
| 16 | `generated/progress_16_n90.gr` | 90 | 299 | teste intermediário |
| 17 | `generated/random_n120_s20260902.gr` | 120 | 379 | caso de maior número de cortes |
| 18 | `generated/progress_18_n160.gr` | 160 | 549 | teste de desempenho |
| 19 | `generated/progress_19_n200.gr` | 200 | 719 | teste de desempenho |
| 20 | `generated/random_n250_s20260903.gr` | 250 | 899 | teste de desempenho maior |
