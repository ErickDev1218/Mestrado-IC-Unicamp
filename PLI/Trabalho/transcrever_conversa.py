#!/usr/bin/env python3
"""Transcreve uma conversa exportada do Claude Code para Markdown legivel.

A exportacao do Claude Code (menu da sessao > Export) gera um .zip com a
transcricao em formato JSONL (um registro JSON por linha). Alem das mensagens,
esse arquivo guarda muitos registros INTERNOS do aplicativo (telemetria das
requisicoes, ambiente, prompt de sistema, lista de ferramentas, ganchos etc.).

Este script gera um Markdown com a CONVERSA completa, em ordem cronologica:
  * cada mensagem do usuario (prompt) e cada resposta do Claude, na integra;
  * o raciocinio do Claude, quando presente na exportacao (bloco recolhivel);
  * as acoes do Claude (comandos executados, arquivos lidos/escritos) e os
    seus resultados, na integra, em blocos recolhiveis (<details>);
  * avisos automaticos (tarefas em segundo plano, lembretes) e resumos de
    contexto, tambem em blocos recolhiveis.
Os registros internos do aplicativo sao omitidos (a contagem por tipo e
impressa no terminal). Se a exportacao tiver dois arquivos .jsonl identicos,
so um e usado. Transcricoes de subagentes, se houver, viram anexos.

Por padrao o .jsonl bruto NAO e copiado: ele contem o prompt de sistema do
aplicativo e dados da sessao, que nao sao prompts nem respostas. Use
--com-original para copia-lo tambem.

Uso:
  python3 transcrever_conversa.py <exportacao.zip | conversa.jsonl> \\
          [-o entrega-final/ia] [--com-original]
"""
import argparse
import collections
import datetime
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import zipfile


# ---------------------------------------------------------------- utilidades
def cerca(texto, linguagem=""):
    """Bloco de codigo Markdown com uma cerca maior que qualquer ``` interna."""
    maior = max([len(m) for m in re.findall(r"`+", texto)] + [2])
    f = "`" * (maior + 1)
    return "%s%s\n%s\n%s" % (f, linguagem, texto.rstrip("\n"), f)


def recolhivel(titulo, corpo):
    # As linhas em branco antes e depois sao necessarias: sem elas, o Markdown
    # (CommonMark) trata o texto seguinte como parte do bloco HTML.
    return "\n<details>\n<summary>%s</summary>\n\n%s\n\n</details>\n" % (titulo, corpo)


def hora(reg):
    t = reg.get("timestamp")
    if not t:
        return ""
    try:
        d = datetime.datetime.fromisoformat(t.replace("Z", "+00:00"))
        return d.astimezone().strftime("%d/%m/%Y %H:%M:%S")
    except ValueError:
        return t


def texto_de(conteudo):
    """Junta o texto de um campo `content` (string ou lista de blocos)."""
    if conteudo is None:
        return ""
    if isinstance(conteudo, str):
        return conteudo
    partes = []
    for b in conteudo:
        if isinstance(b, str):
            partes.append(b)
        elif b.get("type") == "text":
            partes.append(b.get("text", ""))
        elif b.get("type") == "image":
            partes.append("[imagem]")
        else:
            partes.append(json.dumps(b, ensure_ascii=False, indent=2))
    return "\n".join(partes)


def entrada_ferramenta(nome, entrada):
    """Mostra a entrada de uma ferramenta de forma legivel."""
    if not isinstance(entrada, dict):
        return cerca(json.dumps(entrada, ensure_ascii=False, indent=2), "json")
    if nome == "Bash" and "command" in entrada:
        s = cerca(entrada["command"], "bash")
        if entrada.get("description"):
            s = "_%s_\n\n%s" % (entrada["description"], s)
        return s
    if nome == "Write" and "content" in entrada:
        return "`%s`\n\n%s" % (entrada.get("file_path", ""), cerca(entrada["content"]))
    if nome == "Edit" and "old_string" in entrada:
        return "`%s`\n\nantes:\n\n%s\n\ndepois:\n\n%s" % (
            entrada.get("file_path", ""), cerca(entrada["old_string"]),
            cerca(entrada.get("new_string", "")))
    return cerca(json.dumps(entrada, ensure_ascii=False, indent=2), "json")


def rebaixa_titulos(texto, niveis=3):
    """Rebaixa os titulos Markdown (# ...) de uma resposta, fora de blocos de
    codigo, para que fiquem abaixo de '## N. Usuario' e '### Claude' na
    hierarquia do arquivo. O texto em si nao muda."""
    out, cerca_aberta = [], None
    for linha in texto.split("\n"):
        m = re.match(r"^\s*(`{3,}|~{3,})", linha)
        if cerca_aberta is None and m:
            cerca_aberta = m.group(1)
        elif cerca_aberta is not None and m and m.group(1)[0] == cerca_aberta[0] \
                and len(m.group(1)) >= len(cerca_aberta):
            cerca_aberta = None
        elif cerca_aberta is None:
            t = re.match(r"^(#{1,6})(\s.*)$", linha)
            if t:
                linha = "#" * min(6, len(t.group(1)) + niveis) + t.group(2)
        out.append(linha)
    return "\n".join(out)


def literal(texto):
    """Mensagem do usuario exibida literalmente: '<' vira '&lt;', para que um
    texto como <pasted_content> nao seja interpretado como HTML."""
    return texto.replace("&", "&amp;").replace("<", "&lt;")


def eh_automatica(reg, texto):
    """Mensagem do 'usuario' que na verdade foi injetada pelo aplicativo."""
    if reg.get("isMeta"):
        return True
    t = texto.strip()
    return (t.startswith("<system-reminder>") or t.startswith("<task-notification>")
            or t.startswith("<command-") or t.startswith("<local-command"))


# ---------------------------------------------------------------- conversao
def converter(registros, titulo):
    out = ["# %s\n" % titulo]
    omitidos = collections.Counter()
    turno = 0
    ultimo_papel = None
    for reg in registros:
        tipo = reg.get("type")
        msg = reg.get("message") or {}
        conteudo = msg.get("content")

        if tipo == "user":
            blocos = conteudo if isinstance(conteudo, list) else [conteudo]
            resultados = [b for b in blocos if isinstance(b, dict) and b.get("type") == "tool_result"]
            if resultados:                               # resultado de ferramenta
                for b in resultados:
                    corpo = texto_de(b.get("content"))
                    rotulo = "Resultado" + (" (erro)" if b.get("is_error") else "")
                    out.append(recolhivel(rotulo, cerca(corpo)))
                continue
            texto = texto_de(conteudo)
            if texto.strip().startswith("[Request interrupted by user"):
                out.append("\n_[o usuário interrompeu a resposta em andamento — %s]_\n" % hora(reg))
                continue
            if eh_automatica(reg, texto):
                out.append(recolhivel("Mensagem automática do aplicativo (%s)" % hora(reg),
                                      cerca(texto)))
                continue
            turno += 1
            out.append("\n---\n\n## %d. Usuário — %s\n\n%s\n" % (turno, hora(reg), literal(texto)))
            ultimo_papel = "user"

        elif tipo == "assistant":
            if ultimo_papel != "assistant":
                out.append("\n### Claude — %s\n" % hora(reg))
                ultimo_papel = "assistant"
            blocos = conteudo if isinstance(conteudo, list) else [conteudo]
            for b in blocos:
                if isinstance(b, str):
                    out.append(rebaixa_titulos(b) + "\n")
                elif b.get("type") == "text":
                    out.append(rebaixa_titulos(b.get("text", "")) + "\n")
                elif b.get("type") == "thinking":
                    if b.get("thinking", "").strip():
                        out.append(recolhivel("Raciocínio", b["thinking"]))
                elif b.get("type") == "redacted_thinking":
                    out.append("_[raciocínio não disponível na exportação]_\n")
                elif b.get("type") == "tool_use":
                    nome = b.get("name", "?")
                    out.append(recolhivel("Ação: <code>%s</code>" % nome,
                                          entrada_ferramenta(nome, b.get("input"))))
                else:
                    out.append(recolhivel("Bloco do tipo %s" % b.get("type"),
                                          cerca(json.dumps(b, ensure_ascii=False, indent=2), "json")))

        elif tipo == "summary":
            out.append(recolhivel("Resumo automático do contexto",
                                  cerca(reg.get("summary", ""))))

        elif tipo == "attachment" and (reg.get("attachment") or {}).get("type") == "queued_command":
            texto = (reg.get("attachment") or {}).get("prompt", "")
            out.append(recolhivel("Mensagem automática do aplicativo (%s)" % hora(reg),
                                  cerca(texto if isinstance(texto, str) else
                                        json.dumps(texto, ensure_ascii=False, indent=2))))

        else:                                            # registro interno: omitido
            a = reg.get("attachment")
            omitidos["%s%s" % (tipo, ("/" + a.get("type")) if isinstance(a, dict) else "")] += 1
    return "\n".join(out) + "\n", turno, omitidos


def ler_jsonl(caminho):
    regs, ruins = [], 0
    with open(caminho, encoding="utf-8") as f:
        for linha in f:
            linha = linha.strip()
            if not linha:
                continue
            try:
                regs.append(json.loads(linha))
            except json.JSONDecodeError:
                ruins += 1
    return regs, ruins


def sha256(caminho):
    h = hashlib.sha256()
    with open(caminho, "rb") as f:
        for bloco in iter(lambda: f.read(1 << 20), b""):
            h.update(bloco)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("entrada", help="o .zip exportado ou um arquivo .jsonl")
    ap.add_argument("-o", "--saida", default=os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "entrega-final", "ia"))
    ap.add_argument("--com-original", action="store_true",
                    help="copia tambem o .jsonl bruto para a pasta de saida")
    a = ap.parse_args()
    os.makedirs(a.saida, exist_ok=True)

    with tempfile.TemporaryDirectory() as tmp:
        if zipfile.is_zipfile(a.entrada):
            with zipfile.ZipFile(a.entrada) as z:
                nomes = [n for n in z.namelist() if n.endswith(".jsonl")]
                for n in nomes:
                    z.extract(n, tmp)
                arquivos = [os.path.join(tmp, n) for n in nomes]
        else:
            arquivos = [a.entrada]
        if not arquivos:
            sys.exit("nenhum arquivo .jsonl encontrado em " + a.entrada)

        # Remove arquivos identicos (a exportacao pode trazer a mesma conversa
        # com dois nomes) e poe a conversa principal antes dos subagentes.
        unicos, vistos = [], set()
        for arq in sorted(arquivos, key=lambda p: ("subagent" in p.lower(), p)):
            h = sha256(arq)
            if h in vistos:
                print("ignorado (identico a outro arquivo): %s" % os.path.basename(arq))
                continue
            vistos.add(h)
            unicos.append(arq)

        partes, total_turnos, omitidos_total = [], 0, collections.Counter()
        for i, arq in enumerate(unicos):
            # O .jsonl ja esta em ordem cronologica (cada registro e acrescentado
            # ao fim do arquivo); a ordem do arquivo e mantida.
            regs, ruins = ler_jsonl(arq)
            titulo = ("Conversa com o Claude (Claude Code)" if i == 0 else
                      "Anexo: transcrição de subagente (%s)" % os.path.basename(arq))
            md, turnos, omitidos = converter(regs, titulo)
            if ruins:
                md += "\n_[%d linha(s) ilegíveis do arquivo original foram ignoradas]_\n" % ruins
            partes.append(md)
            total_turnos += turnos
            omitidos_total += omitidos
            print("%s: %d registros, %d prompts do usuario" % (os.path.basename(arq), len(regs), turnos))
            if a.com_original:
                destino = os.path.join(a.saida, "conversa_original%s.jsonl" %
                                       ("" if i == 0 else "_anexo%d" % i))
                shutil.copyfile(arq, destino)

    cabecalho = (
        "Transcrição gerada por `transcrever_conversa.py` a partir da exportação do "
        "Claude Code (aplicativo Claude, aba Code). Os prompts do usuário e as respostas "
        "do Claude estão na íntegra e em ordem cronológica; o raciocínio do Claude, as "
        "suas ações (comandos executados, arquivos lidos e escritos) e os resultados "
        "dessas ações estão nos blocos recolhíveis (clique para abrir). Registros internos "
        "do aplicativo (telemetria das requisições, ambiente, prompt de sistema, lista de "
        "ferramentas) não fazem parte da conversa e foram omitidos.\n\n")
    saida = os.path.join(a.saida, "conversa.md")
    with open(saida, "w", encoding="utf-8") as f:
        f.write(cabecalho + "\n\n".join(partes))
    print("registros internos omitidos:", dict(omitidos_total.most_common()))
    print("gerado: %s (%d prompts do usuario)" % (saida, total_turnos))


if __name__ == "__main__":
    main()
