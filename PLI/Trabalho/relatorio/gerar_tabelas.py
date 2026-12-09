#!/usr/bin/env python3
"""Gera as tabelas e o grafico do capitulo de resultados a partir de
dados/resultados.csv (produzido por coletar_resultados.py)."""
import csv
import os

AQUI = os.path.dirname(os.path.abspath(__file__))
D = os.path.join(AQUI, "dados")
R = list(csv.DictReader(open(os.path.join(D, "resultados.csv"))))


def i(x):
    return int(x) if x not in ("", None) else 0


def f(x):
    return float(x) if x not in ("", None) else 0.0


def nome(r):
    return "\\arq{%s}" % r["arquivo"].replace(".txt", "")


def virg(x, casas=2):
    return ("%.*f" % (casas, x)).replace(".", "{,}")


def escreve(arq, linhas):
    with open(os.path.join(D, arq), "w") as fh:
        fh.write("\n".join(linhas) + "\n")


# ------------------------------------------------------------- resumo por grupo
grupos = ["exemplo", "pequenas", "ramificacao", "medias", "grandes"]
L = ["\\begin{tabular}{@{}lrrrrrrr@{}}", "\\toprule",
     "conjunto & inst. & ótimo & \\shortstack[r]{heurística\\\\ótima} & "
     "\\shortstack[r]{ótimo\\\\na raiz} & \\shortstack[r]{com\\\\árvore} & "
     "\\shortstack[r]{tempo\\\\médio (s)} & \\shortstack[r]{tempo\\\\máx. (s)} \\\\", "\\midrule"]
for g in grupos:
    rs = [r for r in R if r["grupo"] == g]
    otimo = sum(i(r["otimo"]) for r in rs)
    heur = sum(i(r["heur_otima"]) for r in rs)
    raiz = sum(1 for r in rs if not i(r["heur_otima"]) and i(r["ramificados"]) == 0 and i(r["otimo"]))
    arv = sum(1 for r in rs if i(r["ramificados"]) > 0)
    tm = sum(f(r["tempo"]) for r in rs) / len(rs)
    tx = max(f(r["tempo"]) for r in rs)
    L.append("\\arq{%s} & %d & %d & %d & %d & %d & %s & %s \\\\" % (
        g, len(rs), otimo, heur, raiz, arv, virg(tm), virg(tx)))
tot = len(R)
L += ["\\midrule", "total & %d & %d & %d & %d & %d & & \\\\" % (
    tot, sum(i(r["otimo"]) for r in R), sum(i(r["heur_otima"]) for r in R),
    sum(1 for r in R if not i(r["heur_otima"]) and i(r["ramificados"]) == 0 and i(r["otimo"])),
    sum(1 for r in R if i(r["ramificados"]) > 0)), "\\bottomrule", "\\end{tabular}"]
escreve("tab_resumo.tex", L)

# ------------------------------------------------------------- ramificacao
L = ["\\begin{longtable}{@{}lrrrrrrr@{}}", "\\toprule",
     "instância & $n$ & $\\zlp$ (raiz) & $\\lceil\\zlp\\rceil$ & $\\OPT$ & nós & ramif. & "
     "tempo (s) \\\\", "\\midrule", "\\endhead"]
for r in [r for r in R if r["grupo"] == "ramificacao"]:
    L.append("%s & %s & %s & %s & %s & %s & %s & %s \\\\" % (
        nome(r), r["n"], virg(f(r["z_raiz"]), 4), r["lb_raiz"], r["opt"], r["nos"],
        r["ramificados"], virg(f(r["tempo"]), 3)))
L += ["\\bottomrule", "\\end{longtable}"]
escreve("tab_ramificacao.tex", L)

# ------------------------------------------------------------- medias e grandes (com B&P)
sel = [r for r in R if r["grupo"] in ("medias", "grandes") and not i(r["heur_otima"])]
for r in sel:   # a tabela junta valor, LB e ceil(z_LP): confere que sao iguais
    assert r["valor"] == r["lb"] == r["lb_raiz"], r["arquivo"]
L = ["\\begin{longtable}{@{}lrrrrrrrr@{}}", "\\toprule",
     "instância & $n$ & FFD & $\\zlp$ & ótimo & nós & colunas & "
     "PLs & tempo (s) \\\\", "\\midrule", "\\endhead"]
for r in sel:
    L.append("%s & %s & %s & %s & %s & %s & %s & %s & %s \\\\" % (
        nome(r), r["n"], r["ffd"], virg(f(r["z_raiz"]), 2), r["valor"],
        r["nos"], r["colunas"], r["pls"], virg(f(r["tempo"]), 2)))
L += ["\\bottomrule", "\\end{longtable}"]
escreve("tab_grandes.tex", L)

# ------------------------------------------------------------- pricing e arredondamento
L = ["\\begin{longtable}{@{}lrrrrrrrrr@{}}", "\\toprule",
     "instância & H1 & H2 & exato & cham. exato & $t$ exato & cham. arred. & sucessos & "
     "$t$ arred. & oport. Farley \\\\", "\\midrule", "\\endhead"]
for r in sel:
    L.append("%s & %s & %s & %s & %s & %s & %s & %s & %s & %s \\\\" % (
        nome(r), r["h1"], r["h2"], r["col_exato"], r["cham_exato"], virg(f(r["t_exato"])),
        r["arred_cham"], r["arred_suc"], virg(f(r["t_arred"])), r["farley_oport"]))
L += ["\\bottomrule", "\\end{longtable}"]
escreve("tab_pricing.tex", L)

# ------------------------------------------------------------- agregados para o texto
todos = [r for r in R if not i(r["heur_otima"])]
h1 = sum(i(r["h1"]) for r in todos)
h2 = sum(i(r["h2"]) for r in todos)
ex = sum(i(r["col_exato"]) for r in todos)
tot_col = h1 + h2 + ex
cham = sum(i(r["cham_exato"]) for r in todos)
pls = sum(i(r["pls"]) for r in todos)
escreve("agregados.tex", [
    "\\newcommand{\\aggHUm}{%d}" % h1,
    "\\newcommand{\\aggHDois}{%d}" % h2,
    "\\newcommand{\\aggExato}{%d}" % ex,
    "\\newcommand{\\aggHUmPct}{%s}" % virg(100.0 * h1 / tot_col, 1),
    "\\newcommand{\\aggHDoisPct}{%s}" % virg(100.0 * h2 / tot_col, 1),
    "\\newcommand{\\aggExatoPct}{%s}" % virg(100.0 * ex / tot_col, 1),
    "\\newcommand{\\aggChamadas}{%d}" % cham,
    "\\newcommand{\\aggPLs}{%d}" % pls,
    "\\newcommand{\\aggChamadasPct}{%s}" % virg(100.0 * cham / pls, 1),
    "\\newcommand{\\aggInstBP}{%d}" % len(todos),
])

# ------------------------------------------------------------- grafico: decomposicao do tempo
g = [r for r in R if r["grupo"] == "grandes" and not i(r["heur_otima"])]
ABREV = {"densidade20": "d20", "densidade50": "d50", "pequenas": "peq", "semconf": "sem"}
rot = []
for r in g:
    fam, n, s = r["arquivo"].replace(".txt", "").split("_")
    rot.append("%s/%d/%s" % (ABREV[fam], int(n[1:]), s))
def coords(campo):
    out = []
    for k, r in enumerate(g):
        if campo == "resto":
            v = max(0.0, f(r["tempo"]) - f(r["t_exato"]) - f(r["t_arred"]))
        else:
            v = f(r[campo])
        out.append("(%d,%.3f)" % (k, v))
    return " ".join(out)
G = ["\\begin{tikzpicture}",
     "\\begin{axis}[ybar stacked, bar width=7pt, width=\\textwidth, height=7.5cm,",
     "  ylabel={tempo (s)}, xtick={%s}," % ",".join(str(k) for k in range(len(g))),
     "  xticklabels={%s}," % ",".join("{%s}" % x for x in rot),
     "  x tick label style={rotate=60,anchor=east,font=\\scriptsize}, ymin=0,",
     "  legend style={at={(0.02,0.98)},anchor=north west,font=\\scriptsize},",
     "  enlarge x limits=0.04]",
     "\\addplot[fill=blue!55] coordinates {%s};" % coords("t_exato"),
     "\\addplot[fill=orange!70] coordinates {%s};" % coords("t_arred"),
     "\\addplot[fill=gray!40] coordinates {%s};" % coords("resto"),
     "\\legend{pricing exato, arredondamento, {resto (PLs, heurísticas e árvore)}}",
     "\\end{axis}", "\\end{tikzpicture}"]
escreve("grafico_tempo.tex", G)
print("tabelas geradas em dados/")
