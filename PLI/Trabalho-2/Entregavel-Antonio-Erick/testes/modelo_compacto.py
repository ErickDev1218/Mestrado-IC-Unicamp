#!/usr/bin/env python3
"""Escreve (em formato LP do Gurobi) uma formulacao compacta do problema,
usada SOMENTE para conferir o valor otimo do branch-and-price em instancias
pequenas (gurobi_cl ResultFile=sol.sol modelo.lp).

  min sum_j y_j
  sum_j x_ij = 1                      para todo item i
  sum_i s_i x_ij <= C y_j             para todo recipiente j
  sum_{i in S_t} x_ij <= y_j          para toda classe t e recipiente j
  y_j >= y_{j+1}                      (quebra de simetria)

Uso: modelo_compacto.py instancia.txt > modelo.lp
"""
import sys


def read(fn):
    tok = []
    for line in open(fn):
        if line.startswith("#"):
            continue
        tok += line.split()
    tok = list(map(int, tok))
    n, C, k = tok[0], tok[1], tok[2]
    s = tok[3:3 + n]
    pos = 3 + n
    cls = []
    for _ in range(k):
        m = tok[pos]
        cls.append(sorted(set(tok[pos + 1:pos + 1 + m])))
        pos += 1 + m
    return n, C, s, cls


def main():
    n, C, s, cls = read(sys.argv[1])
    U = n
    out = ["Minimize", " " + " + ".join("y%d" % j for j in range(U)), "Subject To"]
    for i in range(n):
        out.append(" a%d: " % i + " + ".join("x%d_%d" % (i, j) for j in range(U)) + " = 1")
    for j in range(U):
        out.append(" c%d: " % j + " + ".join("%d x%d_%d" % (s[i], i, j) for i in range(n))
                   + " - %d y%d <= 0" % (C, j))
        for t, S in enumerate(cls):
            if len(S) >= 2:
                out.append(" k%d_%d: " % (t, j) + " + ".join("x%d_%d" % (i - 1, j) for i in S)
                           + " - y%d <= 0" % j)
        if j + 1 < U:
            out.append(" sym%d: y%d - y%d >= 0" % (j, j, j + 1))
    out.append("Binary")
    out.append(" " + " ".join("y%d" % j for j in range(U)))
    out.append(" " + " ".join("x%d_%d" % (i, j) for i in range(n) for j in range(U)))
    out.append("End")
    print("\n".join(out))


if __name__ == "__main__":
    main()
