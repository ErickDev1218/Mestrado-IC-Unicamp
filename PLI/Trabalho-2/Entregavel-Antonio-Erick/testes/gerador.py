#!/usr/bin/env python3
"""Gera instancias aleatorias do Bin Packing com Classes de Conflito.

Uso: gerador.py n C smin smax k cmin cmax semente > arquivo.txt
  n          numero de itens
  C          capacidade
  smin smax  tamanhos sorteados uniformemente em [smin, smax] (limitados a C)
  k          numero de classes de conflito
  cmin cmax  tamanho de cada classe sorteado em [cmin, cmax]
  semente    semente do gerador
"""
import random
import sys


def main():
    if len(sys.argv) != 9:
        print(__doc__, file=sys.stderr)
        sys.exit(1)
    n, C, smin, smax, k, cmin, cmax, seed = map(int, sys.argv[1:])
    rnd = random.Random(seed)
    sizes = [min(C, rnd.randint(smin, smax)) for _ in range(n)]
    print("# gerador.py %s" % " ".join(sys.argv[1:]))
    print("# n (itens), C (capacidade), k (classes de conflito)")
    print(n, C, k)
    print("# tamanhos s_1 ... s_n")
    print(" ".join(map(str, sizes)))
    print("# classes: m_t seguido dos itens da classe")
    for _ in range(k):
        m = rnd.randint(cmin, min(cmax, n))
        items = sorted(rnd.sample(range(1, n + 1), m))
        print(m, " ".join(map(str, items)))


if __name__ == "__main__":
    main()
