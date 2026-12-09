#!/usr/bin/env python3
"""Verifica, de forma independente do C++, um arquivo de saida do binpack.

Confere:
  1. formato (Secao 9.3) e numero de recipientes = valor;
  2. viabilidade: particao de {1..n}, capacidade e conflitos;
  3. LB_trivial <= limitante <= valor;
  4. se o OPT for informado (--opt ou --csv): limitante <= OPT <= valor e,
     se limitante == valor (otimalidade declarada), valor == OPT.

Uso:
  verificar_saida.py instancia.txt saida.txt [--opt 4 | --csv otimos.csv]
Codigo de saida 0 se tudo esta correto, 1 caso contrario.
"""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from instancia import Instancia, ler_saida  # noqa: E402


def verificar(inst, valor, lb, recipientes, opt=None):
    erros = []
    if valor != len(recipientes):
        erros.append("valor %d != numero de recipientes %d" % (valor, len(recipientes)))
    visto = [0] * (inst.n + 1)
    for b, B in enumerate(recipientes, 1):
        for i in B:
            if i < 1 or i > inst.n:
                erros.append("recipiente %d tem item invalido %d" % (b, i))
                continue
            visto[i] += 1
        if any(i < 1 or i > inst.n for i in B):
            continue
        carga = sum(inst.s[i] for i in B)
        if carga > inst.C:
            erros.append("recipiente %d com carga %d > C = %d" % (b, carga, inst.C))
        for x in range(len(B)):
            for y in range(x + 1, len(B)):
                if B[y] in inst.conflito[B[x]]:
                    erros.append("recipiente %d tem os itens em conflito %d e %d"
                                 % (b, B[x], B[y]))
    for i in range(1, inst.n + 1):
        if visto[i] != 1:
            erros.append("item %d aparece %d vezes" % (i, visto[i]))
    lbt = inst.limitante_trivial()
    if lb < lbt:
        erros.append("limitante %d < limitante trivial %d" % (lb, lbt))
    if lb > valor:
        erros.append("limitante %d > valor %d" % (lb, valor))
    if opt is not None:
        if lb > opt:
            erros.append("limitante %d > OPT %d (limitante INVALIDO)" % (lb, opt))
        if valor < opt:
            erros.append("valor %d < OPT %d (impossivel)" % (valor, opt))
        if lb == valor and valor != opt:
            erros.append("declarou otimo %d mas OPT = %d" % (valor, opt))
    return erros


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("instancia")
    ap.add_argument("saida")
    ap.add_argument("--opt", type=int)
    ap.add_argument("--csv", help="CSV gerado por forca_bruta.py")
    a = ap.parse_args()

    inst = Instancia.ler(a.instancia)
    opt = a.opt
    if opt is None and a.csv:
        with open(a.csv) as f:
            for r in csv.DictReader(f):
                if r["arquivo"] == os.path.basename(a.instancia):
                    opt = int(r["opt"])
    try:
        valor, lb, recipientes = ler_saida(a.saida)
    except Exception as e:  # formato invalido
        print("ERRO de formato: %s" % e)
        sys.exit(1)
    erros = verificar(inst, valor, lb, recipientes, opt)
    nome = os.path.basename(a.instancia)
    if erros:
        print("FALHOU %s:" % nome)
        for e in erros:
            print("  - " + e)
        sys.exit(1)
    print("OK %s: valor %d, limitante %d%s%s" % (
        nome, valor, lb, "" if opt is None else ", OPT %d" % opt,
        " (otimo provado)" if lb == valor else ""))


if __name__ == "__main__":
    main()
