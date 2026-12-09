"""Leitura e escrita de instancias e saidas (formatos das Secoes 9.2 e 9.3).

Modulo auxiliar usado pelos scripts de teste. Convencoes: itens 1..n,
classes S_1..S_k na ordem do arquivo, repeticoes dentro de uma classe sao
ignoradas.
"""


def _tokens(caminho):
    toks = []
    with open(caminho) as f:
        for linha in f:
            s = linha.strip()
            if not s or s.startswith("#"):
                continue
            toks.extend(s.split())
    return toks


class Instancia:
    def __init__(self, n, C, tamanhos, classes):
        self.n = n                      # numero de itens
        self.C = C                      # capacidade
        self.s = [0] + list(tamanhos)   # s[i], i = 1..n (posicao 0 nao usada)
        self.classes = [sorted(set(c)) for c in classes]
        self.k = len(self.classes)
        # conflito[i] = conjunto dos itens que nao podem ficar com i
        self.conflito = [set() for _ in range(n + 1)]
        for c in self.classes:
            for a in c:
                for b in c:
                    if a != b:
                        self.conflito[a].add(b)

    def limitante_trivial(self):
        total = sum(self.s)
        lb = (total + self.C - 1) // self.C
        for c in self.classes:
            lb = max(lb, len(c))
        return lb

    def recipiente_valido(self, B):
        if sum(self.s[i] for i in B) > self.C:
            return False
        for a in B:
            if self.conflito[a] & set(B):
                return False
        return True

    @staticmethod
    def ler(caminho):
        t = _tokens(caminho)
        p = 0

        def prox():
            nonlocal p
            v = int(t[p])
            p += 1
            return v

        n, C, k = prox(), prox(), prox()
        tamanhos = [prox() for _ in range(n)]
        classes = []
        for _ in range(k):
            m = prox()
            classes.append([prox() for _ in range(m)])
        return Instancia(n, C, tamanhos, classes)

    def escrever(self, caminho, comentario=None):
        with open(caminho, "w") as f:
            if comentario:
                f.write("# %s\n" % comentario)
            f.write("# n (itens), C (capacidade), k (classes de conflito)\n")
            f.write("%d %d %d\n" % (self.n, self.C, self.k))
            f.write("# tamanhos s_1 ... s_n\n")
            f.write(" ".join(str(x) for x in self.s[1:]) + "\n")
            f.write("# classes: m_t seguido dos itens da classe\n")
            for c in self.classes:
                f.write(" ".join(str(x) for x in [len(c)] + c) + "\n")


def ler_saida(caminho):
    """Devolve (valor, limitante, lista de recipientes)."""
    t = []
    with open(caminho) as f:
        for linha in f:
            s = linha.strip()
            if not s or s.startswith("#"):
                continue
            t.append([int(x) for x in s.split()])
    valor, lb, m = t[0][0], t[1][0], t[2][0]
    recipientes = t[3:]
    if len(recipientes) != m:
        raise ValueError("arquivo diz %d recipientes mas tem %d linhas" % (m, len(recipientes)))
    return valor, lb, recipientes


def escrever_saida(caminho, valor, lb, recipientes):
    with open(caminho, "w") as f:
        f.write("# valor da solucao (numero de recipientes)\n%d\n" % valor)
        f.write("# limitante inferior\n%d\n" % lb)
        f.write("# numero de recipientes\n%d\n" % len(recipientes))
        f.write("# itens de cada recipiente\n")
        for B in recipientes:
            f.write(" ".join(str(i) for i in B) + "\n")
