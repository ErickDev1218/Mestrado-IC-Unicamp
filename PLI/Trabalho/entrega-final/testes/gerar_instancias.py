#!/usr/bin/env python3
"""Gerador de instancias do Bin Packing com Classes de Conflito.

Familias:
  semconf    k = 0 (bin packing classico)
  pequenas   cerca de n/2 classes de 2 a 4 itens, sorteadas (podem se sobrepor)
  grandes    1 a 3 classes com 30%-60% dos itens cada (max|S_t| tende a
             superar a cota de volume)
  densidade  cada par {i,j} vira uma classe de 2 itens com probabilidade d
             (grafo de conflitos aleatorio de densidade d)

Os tamanhos sao inteiros uniformes em [smin*C, smax*C] (pelo menos 1).

Uso:
  uma instancia:  gerar_instancias.py -F pequenas -n 10 -C 100 -s 3 -o arq.txt
  lote padrao:    gerar_instancias.py --lote instancias
"""
import argparse
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instancia import Instancia  # noqa: E402

FAMILIAS = ["semconf", "pequenas", "grandes", "densidade"]


def gerar(familia, n, C, semente, smin=0.1, smax=0.5, d=0.3):
    rnd = random.Random(semente)
    lo = max(1, int(round(smin * C)))
    hi = max(lo, min(C, int(round(smax * C))))
    tamanhos = [rnd.randint(lo, hi) for _ in range(n)]
    itens = list(range(1, n + 1))
    classes = []
    if familia == "semconf":
        pass
    elif familia == "pequenas":
        for _ in range(max(1, n // 2)):
            m = rnd.randint(2, min(4, n))
            classes.append(sorted(rnd.sample(itens, m)))
    elif familia == "grandes":
        for _ in range(rnd.randint(1, 3)):
            m = max(2, int(round(rnd.uniform(0.3, 0.6) * n)))
            classes.append(sorted(rnd.sample(itens, m)))
    elif familia == "densidade":
        for i in range(1, n + 1):
            for j in range(i + 1, n + 1):
                if rnd.random() < d:
                    classes.append([i, j])
    else:
        raise ValueError("familia desconhecida: " + familia)
    return Instancia(n, C, tamanhos, classes)


def nome(familia, n, semente, d=None):
    if familia == "densidade":
        return "%s%02d_n%03d_s%d.txt" % (familia, int(round(100 * d)), n, semente)
    return "%s_n%03d_s%d.txt" % (familia, n, semente)


def lote(raiz):
    """Gera o conjunto padrao de testes em raiz/{pequenas,medias,grandes}."""
    grupos = [
        # (subdiretorio, valores de n, sementes)
        ("pequenas", [6, 8, 10, 12], [1, 2, 3]),   # OPT por forca bruta
        ("medias", [30, 60], [1, 2]),
        ("grandes", [120, 200], [1, 2]),
    ]
    total = 0
    for sub, ns, sementes in grupos:
        pasta = os.path.join(raiz, sub)
        os.makedirs(pasta, exist_ok=True)
        for n in ns:
            for sem in sementes:
                for fam in FAMILIAS:
                    ds = [0.2, 0.5] if fam == "densidade" else [None]
                    for d in ds:
                        inst = gerar(fam, n, 100, sem, d=d if d else 0.3)
                        com = "familia=%s n=%d C=100 semente=%d" % (fam, n, sem)
                        if d:
                            com += " d=%.2f" % d
                        inst.escrever(os.path.join(pasta, nome(fam, n, sem, d)), com)
                        total += 1
    print("%d instancias geradas em %s" % (total, raiz))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-F", "--familia", choices=FAMILIAS)
    ap.add_argument("-n", type=int, default=10)
    ap.add_argument("-C", type=int, default=100)
    ap.add_argument("-s", "--semente", type=int, default=1)
    ap.add_argument("--smin", type=float, default=0.1, help="tamanho minimo / C")
    ap.add_argument("--smax", type=float, default=0.5, help="tamanho maximo / C")
    ap.add_argument("-d", type=float, default=0.3, help="densidade (familia densidade)")
    ap.add_argument("-o", "--saida", help="arquivo de saida (padrao: stdout)")
    ap.add_argument("--lote", metavar="DIR", help="gera o lote padrao em DIR")
    a = ap.parse_args()

    if a.lote:
        lote(a.lote)
        return
    if not a.familia:
        ap.error("informe --familia ou --lote")
    inst = gerar(a.familia, a.n, a.C, a.semente, a.smin, a.smax, a.d)
    com = "familia=%s n=%d C=%d semente=%d" % (a.familia, a.n, a.C, a.semente)
    if a.saida:
        inst.escrever(a.saida, com)
    else:
        inst.escrever("/dev/stdout", com)


if __name__ == "__main__":
    main()
