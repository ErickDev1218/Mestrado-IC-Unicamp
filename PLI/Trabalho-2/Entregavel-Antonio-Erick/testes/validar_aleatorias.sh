#!/bin/bash
# Validacao em instancias aleatorias pequenas: gera 70 instancias com
# gerador.py, roda o binpack (com e sem as heuristicas primais) e compara o
# valor e o limitante gravados com o otimo da formulacao compacta resolvida
# pelo gurobi_cl (modelo_compacto.py).
#   - 40 instancias "faceis" (tamanhos em [1,C], n = 10..18)
#   - 30 instancias com ~3 itens por recipiente (C = 100, tamanhos 20..50,
#     n = 18..27), que obrigam o algoritmo a ramificar.
# Com BP_SEM_HEURISTICAS=1 o arredondamento e o PLI sobre as colunas ficam
# desligados (e a FFD faz uma unica rodada): a incumbente so pode vir de
# solucoes inteiras do PL, o que testa a arvore de Ryan-Foster.
# Uso: testes/validar_aleatorias.sh      (compile antes com "make" em codigo/)
DIR=$(cd "$(dirname "$0")" && pwd)
BIN=${BIN:-$DIR/../codigo/binpack}
TMP=$(mktemp -d)
gera() {   # gera as 70 instancias em $TMP
  for s in $(seq 1 40); do
    n=$((10 + s % 9)); C=$((20 + (s * 7) % 30)); k=$((s % 6))
    python3 "$DIR/gerador.py" $n $C 1 $C $k 2 $((2 + s % 5)) $s > "$TMP/a$s.txt"
  done
  for s in $(seq 1 30); do
    n=$((18 + s % 10)); k=$((2 + s % 8))
    python3 "$DIR/gerador.py" $n 100 20 50 $k 2 4 $s > "$TMP/b$s.txt"
  done
}
gera
ok=0; bad=0
for f in "$TMP"/*.txt; do
  python3 "$DIR/modelo_compacto.py" "$f" > "${f%.txt}.lp"
  opt=$(gurobi_cl TimeLimit=120 Threads=4 "${f%.txt}.lp" 2>&1 | grep -E '^Best objective' | awk '{printf "%d", $3+0.5}')
  for modo in com sem; do
    if [ $modo = sem ]; then
      BP_SEM_HEURISTICAS=1 "$BIN" -f "$f" -o "$TMP/out" -t 30 > "$TMP/log"
    else
      "$BIN" -f "$f" -o "$TMP/out" -t 30 > "$TMP/log"
    fi
    val=$(grep -v '^#' "$TMP/out" | sed -n 1p); lb=$(grep -v '^#' "$TMP/out" | sed -n 2p)
    nos=$(grep -E 'after [0-9]+ nodes' "$TMP/log" | sed -E 's/.*after ([0-9]+) nodes.*/\1/')
    if [ "$val" = "$opt" ] && [ "$lb" = "$opt" ]; then ok=$((ok + 1)); st=OK; else bad=$((bad + 1)); st=ERRO; fi
    echo "$(basename "$f" .txt) heuristicas=$modo valor=$val limitante=$lb otimo=$opt nos=${nos:-0} $st"
  done
done
echo "corretas: $ok   erradas: $bad"
rm -rf "$TMP"
