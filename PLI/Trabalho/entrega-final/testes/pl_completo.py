#!/usr/bin/env python3
"""Calcula z_LP (relaxacao linear de (M) com TODAS as colunas).

Enumera todos os recipientes validos (conjuntos de itens com s(B) <= C e sem
dois itens de uma mesma classe), escreve o PL

    min sum_B x_B   s.a.  sum_{B : i in B} x_B = 1  (i = 1..n),  x_B >= 0

em formato .lp e o resolve com o gurobi_cl (linha de comando do Gurobi).
Nao usa nada do solver em C++: serve para conferir, de forma independente,
o valor z_PMR ao fim da geracao de colunas (Lema 6: z_PMR >= z_LP sempre, e
z_PMR = z_LP quando o pricing exato nao encontra colunas).

Uso:
  pl_completo.py arq1.txt [arq2.txt ...] [--csv zlp.csv] [--max-colunas 300000]
"""
import argparse
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instancia import Instancia  # noqa: E402


def enumerar_recipientes(inst, limite):
    """Lista de recipientes validos (listas de itens); None se passar do limite."""
    res = []
    escolhidos = []

    def rec(i, carga, bloqueados):
        if len(res) > limite:
            return
        if i > inst.n:
            if escolhidos:
                res.append(list(escolhidos))
            return
        rec(i + 1, carga, bloqueados)                     # sem o item i
        if carga + inst.s[i] <= inst.C and i not in bloqueados:
            escolhidos.append(i)                          # com o item i
            rec(i + 1, carga + inst.s[i], bloqueados | inst.conflito[i])
            escolhidos.pop()

    rec(1, 0, frozenset())
    return None if len(res) > limite else res


def escrever_lp(inst, recipientes, caminho):
    por_item = [[] for _ in range(inst.n + 1)]
    for c, B in enumerate(recipientes):
        for i in B:
            por_item[i].append(c)

    def termos(lista, f):
        # quebra expressoes longas em varias linhas (10 termos por linha)
        for a in range(0, len(lista), 10):
            f.write("   " + " + ".join("x%d" % c for c in lista[a:a + 10]))
            f.write("\n" if a + 10 >= len(lista) else " +\n")

    with open(caminho, "w") as f:
        f.write("Minimize\n obj:\n")
        termos(list(range(len(recipientes))), f)
        f.write("Subject To\n")
        for i in range(1, inst.n + 1):
            f.write(" item%d:\n" % i)
            termos(por_item[i], f)
            f.write("   = 1\n")
        f.write("End\n")


def resolver(caminho_lp, pasta):
    sol = os.path.join(pasta, "sol.sol")
    log = os.path.join(pasta, "gurobi.log")
    cmd = ["gurobi_cl", "Threads=1", "LogFile=" + log, "LogToConsole=0",
           "ResultFile=" + sol, caminho_lp]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    with open(sol) as f:
        for linha in f:
            m = re.match(r"#\s*Objective value\s*=\s*(\S+)", linha)
            if m:
                return float(m.group(1))
    raise RuntimeError("valor objetivo nao encontrado em " + sol)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("arquivos", nargs="+")
    ap.add_argument("--csv", help="grava arquivo,n,colunas,zlp em CSV")
    ap.add_argument("--max-colunas", type=int, default=300000)
    a = ap.parse_args()
    if shutil.which("gurobi_cl") is None:
        sys.exit("gurobi_cl nao encontrado no PATH")

    linhas = []
    print("%-34s %4s %8s %12s %6s" % ("instancia", "n", "colunas", "z_LP", "ceil"))
    for arq in a.arquivos:
        inst = Instancia.ler(arq)
        recs = enumerar_recipientes(inst, a.max_colunas)
        nome = os.path.basename(arq)
        if recs is None:
            print("%-34s %4d %8s %12s" % (nome, inst.n, ">limite", "-"))
            continue
        with tempfile.TemporaryDirectory() as pasta:
            lp = os.path.join(pasta, "pl.lp")
            escrever_lp(inst, recs, lp)
            z = resolver(lp, pasta)
        print("%-34s %4d %8d %12.6f %6d" % (nome, inst.n, len(recs), z,
                                            math.ceil(z - 1e-6)))
        linhas.append((nome, inst.n, len(recs), z))
    if a.csv:
        with open(a.csv, "w") as f:
            f.write("arquivo,n,colunas,zlp\n")
            for nome, n, nc, z in linhas:
                f.write("%s,%d,%d,%.9f\n" % (nome, n, nc, z))


if __name__ == "__main__":
    main()
