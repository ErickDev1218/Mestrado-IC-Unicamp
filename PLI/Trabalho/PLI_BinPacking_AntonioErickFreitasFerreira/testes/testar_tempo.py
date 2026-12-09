#!/usr/bin/env python3
"""Testa o limite de tempo do binpack e a validade do limitante gravado.

Para cada instancia e cada tempo T da lista, executa
    binpack -f <instancia> -o <saida> -t T
mede o tempo real (wall clock) da execucao e verifica a saida com
verificar_saida.py (viabilidade, LB <= valor e, se o OPT for conhecido,
LB <= OPT <= valor).

Relata o maior "estouro" (tempo real - T) e qualquer falha.

Uso:
  testar_tempo.py --binpack ../codigo/binpack --tempos 0,0.5,1,2 \\
                  [--csv otimos.csv ...] inst1.txt inst2.txt ...
Os CSVs devem ter as colunas "arquivo" e "opt" (como os de forca_bruta.py).
"""
import argparse
import csv
import os
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instancia import Instancia, ler_saida  # noqa: E402
from verificar_saida import verificar  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("arquivos", nargs="+")
    ap.add_argument("--binpack", required=True)
    ap.add_argument("--tempos", default="0,0.05,0.2,0.5,1,2")
    ap.add_argument("--csv", action="append", default=[])
    a = ap.parse_args()
    tempos = [float(x) for x in a.tempos.split(",")]
    opt = {}
    for c in a.csv:
        with open(c) as f:
            for r in csv.DictReader(f):
                opt[r["arquivo"]] = int(r["opt"])

    falhas = 0
    pior = (-1e9, "")
    print("%-34s %6s %8s %8s %5s %5s %5s  %s" % (
        "instancia", "T", "real", "estouro", "valor", "LB", "OPT", "resultado"))
    with tempfile.TemporaryDirectory() as tmp:
        saida = os.path.join(tmp, "saida.txt")
        for arq in a.arquivos:
            inst = Instancia.ler(arq)
            nome = os.path.basename(arq)
            o = opt.get(nome)
            for T in tempos:
                if os.path.exists(saida):
                    os.remove(saida)
                t0 = time.perf_counter()
                p = subprocess.run([a.binpack, "-f", arq, "-o", saida, "-t", str(T)],
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   universal_newlines=True)
                real = time.perf_counter() - t0
                estouro = real - T
                if estouro > pior[0]:
                    pior = (estouro, "%s com T=%g" % (nome, T))
                if p.returncode != 0 or not os.path.exists(saida):
                    falhas += 1
                    print("%-34s %6g %8.3f %8.3f  FALHA na execucao: %s" % (
                        nome, T, real, estouro, p.stdout.strip().splitlines()[-1:]))
                    continue
                valor, lb, recs = ler_saida(saida)
                erros = verificar(inst, valor, lb, recs, o)
                for linha in p.stdout.splitlines():
                    if "ERRO" in linha or "AVISO" in linha:
                        erros.append("log: " + linha.strip())
                if erros:
                    falhas += 1
                print("%-34s %6g %8.3f %8.3f %5d %5d %5s  %s" % (
                    nome[:34], T, real, estouro, valor, lb, "-" if o is None else o,
                    "OK" if not erros else "FALHOU: " + "; ".join(erros)))
    print("\nexecucoes com falha: %d" % falhas)
    print("maior estouro de tempo: %.3f s (%s)" % pior)
    sys.exit(1 if falhas else 0)


if __name__ == "__main__":
    main()
