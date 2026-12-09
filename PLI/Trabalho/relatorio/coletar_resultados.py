#!/usr/bin/env python3
"""Roda o binpack (compilado de uma copia limpa de entrega-final/) em todas as
instancias de teste e extrai do log as estatisticas usadas no relatorio.

Saidas (nesta pasta):
  dados/resultados.csv   uma linha por instancia
  dados/logs/*.log       o log completo de cada execucao

Uso: python3 coletar_resultados.py [T]      (T padrao: 120 s)
"""
import csv
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
ENTREGA = os.path.join(AQUI, "..", "entrega-final")
sys.path.insert(0, os.path.join(ENTREGA, "testes"))
from instancia import Instancia, ler_saida  # noqa: E402
from verificar_saida import verificar  # noqa: E402

T = float(sys.argv[1]) if len(sys.argv) > 1 else 120.0
DADOS = os.path.join(AQUI, "dados")
os.makedirs(os.path.join(DADOS, "logs"), exist_ok=True)


def num(padrao, texto, grupo=1, conv=float, padrao_valor=None):
    m = re.search(padrao, texto)
    return conv(m.group(grupo)) if m else padrao_valor


def main():
    tmp = tempfile.mkdtemp()
    try:
        shutil.copytree(ENTREGA, os.path.join(tmp, "p"))
        subprocess.run(["make", "-s", "-C", os.path.join(tmp, "p", "codigo")], check=True)
        binpack = os.path.join(tmp, "p", "codigo", "binpack")

        opt = {}
        for c in glob.glob(os.path.join(ENTREGA, "testes", "instancias", "*", "otimos.csv")):
            for r in csv.DictReader(open(c)):
                opt[r["arquivo"]] = int(r["opt"])
        opt["exemplo.txt"] = 4

        arquivos = [os.path.join(ENTREGA, "codigo", "instancias", "exemplo.txt")]
        for grupo in ["pequenas", "ramificacao", "medias", "grandes"]:
            arquivos += sorted(glob.glob(os.path.join(ENTREGA, "testes", "instancias", grupo, "*.txt")))

        linhas = []
        for arq in arquivos:
            nome = os.path.basename(arq)
            grupo = os.path.basename(os.path.dirname(arq))
            if grupo == "instancias":
                grupo = "exemplo"
            saida = os.path.join(tmp, "saida.txt")
            t0 = time.perf_counter()
            p = subprocess.run([binpack, "-f", arq, "-o", saida, "-t", str(T)],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               universal_newlines=True)
            real = time.perf_counter() - t0
            log = p.stdout
            with open(os.path.join(DADOS, "logs", nome.replace(".txt", ".log")), "w") as f:
                f.write(log)
            inst = Instancia.ler(arq)
            valor, lb, recs = ler_saida(saida)
            erros = verificar(inst, valor, lb, recs, opt.get(nome))
            ffd = [int(x) for x in re.findall(r"\): (\d+) bins", log)]
            r = {
                "grupo": grupo, "arquivo": nome, "n": inst.n, "k": inst.k,
                "lb_trivial": inst.limitante_trivial(),
                "volume": sum(inst.s) / inst.C,
                "maior_classe": max([len(c) for c in inst.classes] or [0]),
                "ffd": ffd[-1] if ffd else "",
                "heur_otima": int("heuristica atingiu" in log),
                "z_raiz": num(r"\[Raiz\] geracao de colunas \w+: z_PMR = ([\d.]+)", log),
                "lb_raiz": num(r"=> OPT >= (\d+)", log, conv=int),
                "it_raiz": num(r"\((\d+) iteracoes", log, conv=int),
                "exato_raiz": num(r"colunas, (\d+) chamadas ao exato\)", log, conv=int),
                "valor": valor, "lb": lb, "opt": opt.get(nome, ""),
                "otimo": int(valor == lb),
                "nos": num(r"processados (\d+)", log, conv=int, padrao_valor=0),
                "ramificados": num(r"ramificados (\d+)", log, conv=int, padrao_valor=0),
                "pod_inv": num(r"inviavel (\d+)", log, conv=int, padrao_valor=0),
                "pod_lim": num(r"limitante (\d+), inteiro", log, conv=int, padrao_valor=0),
                "pod_int": num(r"inteiro (\d+)\)", log, conv=int, padrao_valor=0),
                "prof_max": num(r"profundidade max (\d+)", log, conv=int, padrao_valor=0),
                "colunas": num(r"\[B&P\] colunas: (\d+)", log, conv=int, padrao_valor=""),
                "h1": num(r"\(H1 (\d+)", log, conv=int, padrao_valor=0),
                "h2": num(r", H2 (\d+)", log, conv=int, padrao_valor=0),
                "col_exato": num(r", exato (\d+)\)", log, conv=int, padrao_valor=0),
                "pls": num(r"PLs (\d+)", log, conv=int, padrao_valor=0),
                "cham_exato": num(r"; chamadas ao exato (\d+)", log, conv=int, padrao_valor=0),
                "t_exato": num(r"; chamadas ao exato \d+ \(([\d.]+)s\)", log, padrao_valor=0.0),
                "arred_cham": num(r"arredondamento: (\d+) chamadas", log, conv=int, padrao_valor=0),
                "arred_suc": num(r"chamadas, (\d+) com nova", log, conv=int, padrao_valor=0),
                "t_arred": num(r"com nova incumbente \(([\d.]+)s\)", log, padrao_valor=0.0),
                "farley_oport": num(r"teria ocorrido: (\d+)", log, conv=int, padrao_valor=0),
                "inc_arvore": len(re.findall(r"\[B&P\] no \d+ \(prof \d+\): nova incumbente", log)),
                "inc_arred": len(re.findall(r"\[Arred\] no \d+: nova incumbente", log)),
                "tempo": round(real, 3),
                "verificador": "OK" if not erros else "FALHA: " + "; ".join(erros),
            }
            linhas.append(r)
            print("%-34s %-11s valor %4s LB %4s nos %4s  %7.2fs  %s" % (
                nome, grupo, valor, lb, r["nos"], real, r["verificador"]), flush=True)

        with open(os.path.join(DADOS, "resultados.csv"), "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(linhas[0].keys()))
            w.writeheader()
            w.writerows(linhas)
        print("gravado: dados/resultados.csv (%d instancias, T = %g)" % (len(linhas), T))
    finally:
        shutil.rmtree(tmp)


if __name__ == "__main__":
    main()
