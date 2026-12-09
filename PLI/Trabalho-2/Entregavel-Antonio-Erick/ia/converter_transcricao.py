#!/usr/bin/env python3
"""Converte a transcricao exportada do Claude Code (transcript.jsonl, de dentro
do .zip gerado por "Export") em um arquivo Markdown legivel, em ordem
cronologica, com todas as mensagens do usuario, as respostas do assistente e
as chamadas de ferramentas (comandos executados, arquivos escritos) com seus
resultados.

Uso: python3 converter_transcricao.py transcript.jsonl > conversa.md
"""
import json
import sys


def text_of(content):
    """Texto de um bloco de resultado de ferramenta."""
    if isinstance(content, str):
        return content
    out = []
    for b in content or []:
        if b.get("type") == "text":
            out.append(b.get("text", ""))
        elif b.get("type") in ("image", "document"):
            out.append("[%s omitido]" % b.get("type"))
    return "\n".join(out)


def fence(s):
    s = s.rstrip("\n")
    tick = "```"
    while tick in s:
        tick += "`"
    return "%s\n%s\n%s" % (tick, s, tick)


def main():
    out = ["# Conversa com o Claude (Claude Code), em ordem cronologica\n"]
    for line in open(sys.argv[1], encoding="utf-8"):
        d = json.loads(line)
        typ = d.get("type")
        if typ not in ("user", "assistant") or d.get("isSidechain"):
            continue
        msg = d.get("message") or {}
        content = msg.get("content")
        ts = d.get("timestamp", "")[:19].replace("T", " ")
        if typ == "user":
            if isinstance(content, str):
                if content.strip():
                    out.append("\n---\n\n## Usuario (%s)\n\n%s\n" % (ts, content.strip()))
                continue
            for b in content or []:
                if b.get("type") == "text" and b.get("text", "").strip():
                    if b["text"].lstrip().startswith("<system-reminder>"):
                        continue
                    out.append("\n---\n\n## Usuario (%s)\n\n%s\n" % (ts, b["text"].strip()))
                elif b.get("type") == "tool_result":
                    res = text_of(b.get("content"))
                    out.append("**Resultado:**\n\n%s\n" % fence(res if res.strip() else "(sem saida)"))
        else:
            for b in content or []:
                t = b.get("type")
                if t == "text" and b.get("text", "").strip():
                    out.append("\n## Assistente (%s)\n\n%s\n" % (ts, b["text"].strip()))
                elif t == "tool_use":
                    name = b.get("name", "")
                    inp = b.get("input", {})
                    if name.startswith("mcp__ccd_turn__"):
                        continue  # lista de tarefas / resumo da interface
                    if name == "Bash":
                        body = "%s\n\n%s" % (inp.get("description", ""), fence(inp.get("command", "")))
                    elif name == "Write":
                        body = "Arquivo: `%s`\n\n%s" % (inp.get("file_path"), fence(inp.get("content", "")))
                    elif name == "Edit":
                        body = "Arquivo: `%s`\n\nTrecho antigo:\n%s\nTrecho novo:\n%s" % (
                            inp.get("file_path"), fence(inp.get("old_string", "")),
                            fence(inp.get("new_string", "")))
                    else:
                        body = fence(json.dumps(inp, ensure_ascii=False, indent=1))
                    out.append("**Ferramenta `%s`:** %s\n" % (name, body))
    print("\n".join(out))


if __name__ == "__main__":
    main()
