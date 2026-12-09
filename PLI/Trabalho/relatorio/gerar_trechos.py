#!/usr/bin/env python3
"""Gera dados/trechos/*.tex: cada arquivo inclui, com \\lstinputlisting, um trecho
EXATO do codigo entregue (entrega-final/codigo), localizado pela sua primeira linha
(expressao regular) e terminado no fechamento das chaves. Assim o relatorio mostra
sempre o codigo real, com os numeros de linha reais.
"""
import os
import re

AQUI = os.path.dirname(os.path.abspath(__file__))
COD = os.path.join(AQUI, "..", "entrega-final", "codigo")
SAIDA = os.path.join(AQUI, "dados", "trechos")
os.makedirs(SAIDA, exist_ok=True)

# nome -> (arquivo, regex da primeira linha, linhas de comentario antes a incluir)
TRECHOS = {
    "banco_adicionar": ("colunas.cpp", r"^int BancoDeColunas::Adicionar", 0),
    "mestre_construtor": ("mestre.cpp", r"^Mestre::Mestre\(", 0),
    "mestre_adicionar": ("mestre.cpp", r"^int Mestre::AdicionarColuna", 0),
    "mestre_admissiveis": ("mestre.cpp", r"^void Mestre::DefinirAdmissiveis", 0),
    "mestre_resolver": ("mestre.cpp", r"^bool Mestre::Resolver", 0),
    "ordem_gulosa": ("pricing.cpp", r"^static vector<int> OrdemGulosa", 2),
    "guloso": ("pricing.cpp", r"^static double Guloso", 4),
    "pricing_heuristico": ("pricing.cpp", r"^ResultadoPricing PricingHeuristico", 0),
    "exato_construtor": ("pricing_exato.cpp", r"^PricingExato::PricingExato", 0),
    "exato_resolver": ("pricing_exato.cpp", r"^ResultadoExato PricingExato::Resolver", 0),
    "no": ("bnp.cpp", r"^struct No \{", 0),
    "prioridade": ("bnp.cpp", r"^struct MenorPrioridade", 4),
    "uniao_busca": ("bnp.cpp", r"^struct UniaoBusca", 1),
    "calcula_grupos": ("bnp.cpp", r"^static bool CalculaGrupos", 2),
    "filtro": ("bnp.cpp", r"^class FiltroAdmissivel", 0),
    "mochila_no": ("bnp.cpp", r"^static void MontaMochilaNo", 0),
    "geracao_colunas": ("bnp.cpp", r"^static ResultadoCG GeracaoDeColunas", 0),
    "escolhe_par": ("bnp.cpp", r"^static bool EscolhePar", 0),
    "solucao_inteira": ("bnp.cpp", r"^static bool SolucaoInteira", 1),
    "branch_and_price": ("bnp.cpp", r"^void BranchAndPrice", 0),
    "arredondamento": ("arredondamento.cpp", r"^ResultadoArredondamento HeuristicaArredondamento", 0),
    "solve": ("binpacksolver.cpp", r"^void SolveBinPacking", 0),
    "main": ("main.cpp", r"^int main\(", 0),
}


def localizar(linhas, regex):
    ini = next(i for i, l in enumerate(linhas) if re.search(regex, l))
    prof, abriu = 0, False
    for j in range(ini, len(linhas)):
        sem_coment = linhas[j].split("//")[0]
        for ch in sem_coment:
            if ch == "{":
                prof += 1
                abriu = True
            elif ch == "}":
                prof -= 1
        if abriu and prof == 0:
            return ini, j
    raise ValueError("fim nao encontrado: " + regex)


def main():
    for nome, (arq, regex, antes) in TRECHOS.items():
        linhas = open(os.path.join(COD, arq)).read().split("\n")
        a, b = localizar(linhas, regex)
        a -= antes
        caminho = "../entrega-final/codigo/" + arq
        with open(os.path.join(SAIDA, nome + ".tex"), "w") as f:
            f.write("\\lstinputlisting[firstline=%d,lastline=%d,firstnumber=%d,"
                    "title={\\footnotesize\\texttt{%s}, linhas %d--%d}]{%s}\n"
                    % (a + 1, b + 1, a + 1, arq.replace("_", "\\_"), a + 1, b + 1, caminho))
        print("%-20s %-20s linhas %4d-%4d" % (nome, arq, a + 1, b + 1))


if __name__ == "__main__":
    main()
