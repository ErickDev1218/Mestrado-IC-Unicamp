#!/bin/bash
#----------------------------------------------------------------------
# Confere a pasta entrega-final/ contra as regras da Secao 11.2 do
# enunciado, sem compactar nada:
#
#  1. limpa compilacao e temporarios (make clean, __pycache__, .DS_Store,
#     arquivos "._*" do macOS);
#  2. confere que a pasta tem EXATAMENTE codigo/, testes/, ia/ e o README;
#     que codigo/ tem o Makefile; que nao ha executaveis, codigo objeto,
#     bibliotecas, nem copias de sincronizacao do iCloud ("arquivo 2.txt");
#  3. teste de fumaca: copia a pasta para um diretorio temporario, compila
#     com make (sem avisos), roda o exemplo do enunciado e verifica a saida.
#
# Uso: ./verificar_entrega.sh
#----------------------------------------------------------------------
set -e
cd "$(dirname "$0")"
E=entrega-final
erro() { echo "ERRO: $*"; exit 1; }
[ -d "$E" ] || erro "pasta $E/ nao encontrada"

echo "== 1. limpeza"
make -s -C "$E/codigo" clean
find "$E" \( -name __pycache__ -o -name .DS_Store -o -name '._*' \) -prune -exec rm -rf {} +

echo "== 2. conferencia"
itens=$(ls -A "$E" | sort | tr '\n' ' ')
[ "$itens" = "README.md codigo ia testes " ] || erro "a pasta deve ter so README.md, codigo/, ia/ e testes/ (tem: $itens)"
[ -f "$E/codigo/Makefile" ] || erro "falta codigo/Makefile"
[ -n "$(ls -A "$E/ia")" ]   || echo "   AVISO: a pasta ia/ esta vazia (falta a conversa transcrita)"
proibidos=$(find "$E" -type f \( -name '*.o' -o -name '*.a' -o -name '*.so' -o -name '*.dylib' \
            -o -name 'binpack' -o -name '*.tar.gz' -o -name '*.zip' \))
[ -z "$proibidos" ] || erro "arquivos proibidos: $proibidos"
binarios=$(find "$E" -type f -exec file {} + | grep -E 'Mach-O|ELF|PE32' || true)
[ -z "$binarios" ] || erro "executaveis encontrados: $binarios"
copias=$(find "$E" -name '* [0-9]' -o -name '* [0-9].*' -o -name '* [0-9]' | head -5)
[ -z "$copias" ] || erro "copias de sincronizacao (iCloud?): $copias"
echo "   estrutura OK: $itens"
echo "   $(find "$E" -type f | wc -l | tr -d ' ') arquivos; nenhum executavel, objeto, biblioteca ou copia"

echo "== 3. teste de fumaca (copia limpa)"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
cp -R "$E" "$TMP/pacote"
make -s -C "$TMP/pacote/codigo" > "$TMP/make.log" 2>&1 || { cat "$TMP/make.log"; erro "make falhou"; }
if grep -iqE 'warning|error' "$TMP/make.log"; then cat "$TMP/make.log"; erro "make gerou avisos"; fi
( cd "$TMP/pacote/codigo" && ./binpack -f instancias/exemplo.txt -o "$TMP/saida.txt" -t 10 > /dev/null )
python3 -B "$TMP/pacote/testes/verificar_saida.py" "$TMP/pacote/codigo/instancias/exemplo.txt" \
        "$TMP/saida.txt" --opt 4
echo "== $E/ pronta para ser compactada"
