#!/usr/bin/env python3
"""Calcula o OPT de instancias pequenas por dois metodos independentes.

  dfs  busca em profundidade: os itens (em ordem decrescente de tamanho) sao
       colocados um a um em um recipiente ja aberto ou em UM recipiente novo
       (abrir "o recipiente novo" so de uma forma quebra a simetria entre
       recipientes). Poda: recipientes abertos + ceil((volume restante -
       espaco livre)/C) >= melhor conhecido.
  dp   programacao dinamica sobre subconjuntos (bitmask):
       OPT[S] = min { 1 + OPT[S \\ B] : B recipiente valido, B contem o menor
       item de S }.  Custo O(3^n); usado ate n = 14.

Os dois metodos nao compartilham codigo de busca, de modo que um confere o
outro. Este script NAO usa nada do solver em C++.

Uso:
  forca_bruta.py arq1.txt [arq2.txt ...] [--metodo dfs|dp|ambos]
                 [--csv otimos.csv] [-o saida.txt]
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instancia import Instancia, escrever_saida  # noqa: E402

DP_MAX_N = 14


def opt_dfs(inst):
    n, C, s = inst.n, inst.C, inst.s
    ordem = sorted(range(1, n + 1), key=lambda i: (-s[i], i))
    lb_triv = inst.limitante_trivial()
    melhor = [n, [[i] for i in range(1, n + 1)]]   # solucao {1},...,{n} (Fato 1a)
    carga, conteudo = [], []
    resto = [0] * (n + 1)          # resto[p] = soma dos tamanhos de ordem[p:]
    for p in range(n - 1, -1, -1):
        resto[p] = resto[p + 1] + s[ordem[p]]

    def busca(p):
        if melhor[0] == lb_triv:
            return                                   # ja e otimo
        m = len(carga)
        if p == n:
            if m < melhor[0]:
                melhor[0] = m
                melhor[1] = [list(B) for B in conteudo]
            return
        livre = m * C - sum(carga)
        falta = resto[p] - livre
        lb = m + (max(0, falta) + C - 1) // C
        if lb >= melhor[0]:
            return
        i = ordem[p]
        for b in range(m):
            if carga[b] + s[i] <= C and not (inst.conflito[i] & set(conteudo[b])):
                carga[b] += s[i]
                conteudo[b].append(i)
                busca(p + 1)
                conteudo[b].pop()
                carga[b] -= s[i]
        if m + 1 < melhor[0]:                        # recipiente novo
            carga.append(s[i])
            conteudo.append([i])
            busca(p + 1)
            conteudo.pop()
            carga.pop()

    busca(0)
    return melhor[0], melhor[1]


def opt_dp(inst):
    n, C, s = inst.n, inst.C, inst.s
    if n > DP_MAX_N:
        return None, None
    N = 1 << n
    # bit b representa o item b+1
    confmask = [0] * n
    for b in range(n):
        for j in inst.conflito[b + 1]:
            confmask[b] |= 1 << (j - 1)
    peso = [0] * N
    valido = [False] * N
    valido[0] = True
    for S in range(1, N):
        low = (S & -S).bit_length() - 1
        R = S & (S - 1)
        peso[S] = peso[R] + s[low + 1]
        valido[S] = valido[R] and peso[S] <= C and not (confmask[low] & R)
    INF = n + 1
    dp = [INF] * N
    escolha = [0] * N
    dp[0] = 0
    for S in range(1, N):
        low = S & -S
        R = S ^ low
        sub = R
        while True:                                  # todos os sub ⊆ R
            B = sub | low
            if valido[B] and dp[S ^ B] + 1 < dp[S]:
                dp[S] = dp[S ^ B] + 1
                escolha[S] = B
            if sub == 0:
                break
            sub = (sub - 1) & R
    sol, S = [], N - 1
    while S:
        B = escolha[S]
        sol.append([b + 1 for b in range(n) if B >> b & 1])
        S ^= B
    return dp[N - 1], sol


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("arquivos", nargs="+")
    ap.add_argument("--metodo", choices=["dfs", "dp", "ambos"], default="ambos")
    ap.add_argument("--csv", help="grava arquivo,n,opt em CSV")
    ap.add_argument("-o", "--saida", help="grava a solucao otima (so com 1 arquivo)")
    a = ap.parse_args()

    linhas, erro = [], False
    print("%-40s %4s %6s %6s %6s" % ("instancia", "n", "LBtriv", "dfs", "dp"))
    for arq in a.arquivos:
        inst = Instancia.ler(arq)
        v_dfs = v_dp = None
        sol = None
        if a.metodo in ("dfs", "ambos"):
            v_dfs, sol = opt_dfs(inst)
        if a.metodo in ("dp", "ambos"):
            v_dp, sol_dp = opt_dp(inst)
            if sol is None:
                sol = sol_dp
        for B in sol or []:
            assert inst.recipiente_valido(B), "recipiente invalido %s" % B
        valores = [v for v in (v_dfs, v_dp) if v is not None]
        if len(set(valores)) > 1:
            erro = True
        print("%-40s %4d %6d %6s %6s%s" % (
            os.path.basename(arq), inst.n, inst.limitante_trivial(),
            "-" if v_dfs is None else v_dfs, "-" if v_dp is None else v_dp,
            "   <-- DIVERGEM!" if len(set(valores)) > 1 else ""))
        linhas.append((arq, inst.n, valores[0]))
        if a.saida and len(a.arquivos) == 1:
            escrever_saida(a.saida, valores[0], valores[0], sol)
    if a.csv:
        with open(a.csv, "w") as f:
            f.write("arquivo,n,opt\n")
            for arq, n, v in linhas:
                f.write("%s,%d,%d\n" % (os.path.basename(arq), n, v))
    if erro:
        print("ERRO: os metodos divergem em alguma instancia")
        sys.exit(1)


if __name__ == "__main__":
    main()
