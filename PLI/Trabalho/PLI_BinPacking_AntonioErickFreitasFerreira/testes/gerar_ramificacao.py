#!/usr/bin/env python3
"""Gera instancias pequenas que OBRIGAM o branch-and-price a ramificar.

Sorteia instancias pequenas e guarda apenas as que tem ceil(z_LP) < OPT: nelas
o limitante do no raiz nao basta para provar a otimalidade, e a arvore precisa
trabalhar. Sem conflitos, isso e rarissimo: o PL da formulacao por conjuntos
do bin packing quase sempre satisfaz OPT = ceil(z_LP) (propriedade IRUP).
Por isso ha tres modos de sorteio:
  misto      n = 10..14, itens de 15%-60% de C e conflitos variados;
  coloracao  n = 11..16, itens minusculos (2%-12% de C) e grafo de conflitos
             denso (d = 0.3..0.7): a capacidade quase nao importa, OPT e o
             numero cromatico e z_LP o numero cromatico FRACIONARIO, que
             podem ter tetos diferentes (como no grafo de Grotzsch);
  mycielski  o grafo de Grotzsch (Mycielskiano do ciclo C5: chi = 4,
             chi_f = 2.9) com itens renumerados ao acaso, tamanhos aleatorios
             e 0 a 4 itens extras com conflitos aleatorios. Na pratica, os
             sorteios aleatorios quase nunca produzem ceil(z_LP) < OPT; este
             modo e o que produz as instancias.
Alem disso, grava o Mycielskiano do grafo de Petersen (n = 21, chi = 4,
chi_f = 2.9) como uma instancia maior.

  OPT  vem de forca_bruta.py (busca em profundidade);
  z_LP vem de pl_completo.py (todas as colunas, resolvido pelo gurobi_cl).
Nenhum dos dois usa o solver em C++.

Uso:
  gerar_ramificacao.py DIR [--quantas 20] [--tentativas 3000]
Grava as instancias em DIR e os valores em DIR/otimos.csv (arquivo,n,opt,zlp).
(O grafo de Grotzsch original, grotzsch_n011.txt, foi escrito a parte.)
"""
import argparse
import math
import os
import random
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from forca_bruta import opt_dfs  # noqa: E402
from gerar_instancias import gerar  # noqa: E402
from instancia import Instancia  # noqa: E402


def mycielski(n, arestas):
    """Mycielskiano de G = ({1..n}, arestas): vertices u_1..u_n (copia de G),
    w_1..w_n (w_i adjacente aos vizinhos de u_i) e z (adjacente a todo w_i).
    Numeracao: u_i = i, w_i = n + i, z = 2n + 1."""
    E = list(arestas)
    for (a, b) in arestas:
        E.append((n + a, b))
        E.append((n + b, a))
    for i in range(1, n + 1):
        E.append((2 * n + 1, n + i))
    return 2 * n + 1, E


def grotzsch_variante(rnd):
    n0, E = mycielski(5, [(i, i % 5 + 1) for i in range(1, 6)])
    extras = rnd.randint(0, 4)
    n = n0 + extras
    for v in range(n0 + 1, n + 1):               # itens extras
        for w in range(1, v):
            if rnd.random() < 0.3:
                E.append((w, v))
    perm = list(range(1, n + 1))
    rnd.shuffle(perm)                             # renumera os itens
    E = [(perm[a - 1], perm[b - 1]) for (a, b) in E]
    smax = rnd.choice([10, 20, 25])
    tamanhos = [rnd.randint(1, smax) for _ in range(n)]
    return Instancia(n, 100, tamanhos, [sorted(e) for e in E]), "grotzsch", n
from pl_completo import enumerar_recipientes, escrever_lp, resolver  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("pasta")
    ap.add_argument("--quantas", type=int, default=20)
    ap.add_argument("--tentativas", type=int, default=3000)
    a = ap.parse_args()
    if shutil.which("gurobi_cl") is None:
        sys.exit("gurobi_cl nao encontrado no PATH")
    os.makedirs(a.pasta, exist_ok=True)

    rnd = random.Random(2026)
    achadas = []
    for t in range(a.tentativas):
        if len(achadas) >= a.quantas:
            break
        sem = rnd.randint(1, 10 ** 6)
        modo = rnd.random()
        if modo < 0.2:                               # modo misto
            fam = rnd.choice(["semconf", "pequenas", "grandes", "densidade"])
            n = rnd.randint(10, 14)
            smin = rnd.choice([0.15, 0.2, 0.25, 0.3])
            smax = rnd.choice([0.45, 0.5, 0.55, 0.6])
            d = rnd.choice([0.1, 0.2, 0.3])
            inst = gerar(fam, n, 100, sem, smin, smax, d)
            com = "familia=%s n=%d C=100 semente=%d smin=%.2f smax=%.2f d=%.2f" % (
                fam, n, sem, smin, smax, d)
        elif modo < 0.4:                             # modo coloracao
            fam = "densidade"
            n = rnd.randint(11, 16)
            d = rnd.choice([0.3, 0.4, 0.5, 0.6, 0.7])
            inst = gerar(fam, n, 100, sem, 0.02, 0.12, d)
            com = "familia=coloracao n=%d C=100 semente=%d d=%.2f" % (n, sem, d)
        else:                                        # modo mycielski
            inst, fam, n = grotzsch_variante(random.Random(sem))
            com = "variante do grafo de Grotzsch, semente=%d" % sem
        opt, _ = opt_dfs(inst)
        recs = enumerar_recipientes(inst, 10 ** 6)
        with tempfile.TemporaryDirectory() as tmp:
            lp = os.path.join(tmp, "pl.lp")
            escrever_lp(inst, recs, lp)
            zlp = resolver(lp, tmp)
        if math.ceil(zlp - 1e-6) < opt:
            nome = "ramif_%s_n%03d_s%d.txt" % (fam, n, sem)
            com += " | OPT=%d z_LP=%.6f" % (opt, zlp)
            inst.escrever(os.path.join(a.pasta, nome), com)
            achadas.append((nome, n, opt, zlp))
            print("%-36s OPT=%d  z_LP=%.4f  ceil=%d" % (nome, opt, zlp,
                                                        math.ceil(zlp - 1e-6)))
    # Mycielskiano do grafo de Petersen (tamanhos 1, C = 100).
    pet = [(i, i % 5 + 1) for i in range(1, 6)] + [(i, i + 5) for i in range(1, 6)] + \
          [(6 + i, 6 + (i + 2) % 5) for i in range(5)]
    n, E = mycielski(10, pet)
    inst = Instancia(n, 100, [1] * n, [sorted(e) for e in E])
    opt, _ = opt_dfs(inst)
    recs = enumerar_recipientes(inst, 10 ** 6)
    with tempfile.TemporaryDirectory() as tmp:
        lp = os.path.join(tmp, "pl.lp")
        escrever_lp(inst, recs, lp)
        zlp = resolver(lp, tmp)
    nome = "mycielski_petersen_n%03d.txt" % n
    inst.escrever(os.path.join(a.pasta, nome),
                  "Mycielskiano do grafo de Petersen | OPT=%d z_LP=%.6f" % (opt, zlp))
    achadas.append((nome, n, opt, zlp))
    print("%-36s OPT=%d  z_LP=%.4f  ceil=%d" % (nome, opt, zlp, math.ceil(zlp - 1e-6)))

    with open(os.path.join(a.pasta, "otimos.csv"), "w") as f:
        f.write("arquivo,n,opt,zlp\n")
        for nome, n, opt, zlp in achadas:
            f.write("%s,%d,%d,%.9f\n" % (nome, n, opt, zlp))
    print("%d instancias com ceil(z_LP) < OPT em %d tentativas" % (len(achadas), t + 1))


if __name__ == "__main__":
    main()
