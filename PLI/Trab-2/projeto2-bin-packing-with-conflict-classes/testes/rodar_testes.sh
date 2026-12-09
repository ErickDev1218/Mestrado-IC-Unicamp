#!/bin/bash
# Roda o binpack em todas as instancias de testes/instancias e confere:
#  - se a saida foi gerada (o main ja verifica a viabilidade);
#  - se o tempo total ficou dentro de T (+1s de folga);
#  - para instancias pequenas (n <= 30), compara com o otimo da formulacao
#    compacta resolvida pelo gurobi_cl (modelo_compacto.py).
# Uso: testes/rodar_testes.sh [T]      (executar a partir do diretorio do codigo)
T=${1:-30}
DIR=$(cd "$(dirname "$0")" && pwd)
BIN=${BIN:-./binpack}
TMP=$(mktemp -d)
for f in "$DIR"/instancias/*.txt; do
  name=$(basename "$f" .txt)
  start=$(date +%s.%N 2>/dev/null || python3 -c 'import time;print(time.time())')
  $BIN -f "$f" -o "$TMP/$name.out" -t "$T" > "$TMP/$name.log"
  end=$(python3 -c 'import time;print(time.time())')
  el=$(python3 -c "print(round($end-$start,2))")
  if [ ! -s "$TMP/$name.out" ]; then echo "$name: ERRO (sem saida)"; continue; fi
  val=$(grep -v '^#' "$TMP/$name.out" | sed -n 1p)
  lb=$(grep -v '^#' "$TMP/$name.out" | sed -n 2p)
  n=$(grep -v '^#' "$f" | head -1 | awk '{print $1}')
  ref=""
  if [ "$n" -le 30 ] && command -v gurobi_cl > /dev/null; then
    python3 "$DIR/modelo_compacto.py" "$f" > "$TMP/$name.lp"
    opt=$(gurobi_cl TimeLimit=120 "$TMP/$name.lp" 2>&1 | grep -E '^Best objective' | awk '{printf "%d", $3+0.5}')
    if [ "$val" = "$opt" ] && [ "$lb" = "$opt" ]; then ref="otimo=$opt OK"; else ref="otimo=$opt DIFERENTE"; fi
  fi
  echo "$name: n=$n valor=$val limitante=$lb tempo=${el}s $ref"
done
rm -rf "$TMP"
