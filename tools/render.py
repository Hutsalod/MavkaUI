#!/usr/bin/env python3
"""Читає опис UI (рядки з відступами по 2 пробіли) зі stdin, пише HTML у stdout."""
import sys, html, re

ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")

def parse(lines):
    root = {"kind": "корінь", "arg": "", "children": []}
    stack = [(-1, root)]
    for raw in lines:
        if not raw.strip():
            continue
        indent = (len(raw) - len(raw.lstrip(" "))) // 2
        kind, _, arg = raw.strip().partition(" ")
        node = {"kind": kind, "arg": arg, "children": []}
        while stack and stack[-1][0] >= indent:
            stack.pop()
        stack[-1][1]["children"].append(node)
        stack.append((indent, node))
    return root

def render(n):
    k, a, ch = n["kind"], html.escape(n["arg"]), "".join(render(c) for c in n["children"])
    if k == "екран":
        return f'<div class="screen"><div class="bar">{a}</div><div class="body">{ch}</div></div>'
    if k == "колонка":
        return f'<div class="col">{ch}</div>'
    if k == "рядок":
        return f'<div class="row">{ch}</div>'
    if k == "відступ":
        try: px = int(n["arg"])
        except ValueError: px = 8
        return f'<div style="height:{px}px;width:{px}px"></div>'
    if k == "текст":
        return f'<div class="t">{a}</div>'
    if k == "великий_текст":
        return f'<div class="tl">{a}</div>'
    if k == "прокрутка":
        return f'<div class="scroll">{ch}</div>'
    if k == "поле":
        return f'<input placeholder="{n["arg"]}" style="margin:8px 16px;padding:12px;border:1px solid #8896ab;border-radius:10px;width:calc(100% - 32px);box-sizing:border-box">'
    if k == "стек":
        return f'<div style="display:grid">{ch}</div>'
    if k == "картка":
        return f'<div style="background:#e8eef7;border-radius:12px;padding:12px">{ch}</div>'
    if k == "розтягнути":
        return f'<div class="exp">{ch}</div>'
    if k == "поля":
        try: px = int(n["arg"])
        except ValueError: px = 8
        return f'<div style="padding:{px}px">{ch}</div>'
    if k == "кнопка":
        label, _, ev = n["arg"].partition(" @")
        label, _, color = label.partition("^^")      # "напис^^#RRGGBB" — власний колір кнопки
        st = f' style="background:{html.escape(color)}"' if color.startswith("#") else ""
        return f'<button data-event="{html.escape(ev)}"{st}>{html.escape(label)}</button>'
    return f'<div class="unk">невідомий віджет: {html.escape(k)}</div>'

PAGE = """<!doctype html><meta charset=utf-8><title>MavkaUI preview</title>
<style>
body{{margin:0;background:#e8e8ee;display:flex;justify-content:center;padding:30px;font-family:-apple-system,sans-serif}}
.phone{{display:flex;flex-direction:column;width:360px;height:700px;background:#fff;border-radius:36px;box-shadow:0 10px 40px #0004;overflow:hidden;border:10px solid #111}}
.bar{{background:#0057b7;color:#ffd700;padding:18px 16px;font-weight:600;font-size:18px}}
.screen{{display:flex;flex-direction:column;flex:1;min-height:0}} .body{{flex:1;min-height:0;display:flex;flex-direction:column}} .body>.col{{flex:1;min-height:0}} .col{{display:flex;flex-direction:column;align-items:center}} .exp{{flex:1;min-height:0;display:flex;flex-direction:column;align-self:stretch}} .scroll{{flex:1;min-height:0;overflow-y:auto;display:flex;flex-direction:column;align-items:center;align-self:stretch}} .scroll>*{{flex-shrink:0}} .row{{display:flex;gap:8px}} .exp>button{{width:100%;box-sizing:border-box;flex:1}}
.t{{font-size:16px}} .tl{{font-size:64px;font-weight:700}}
button{{background:#0057b7;color:#fff;border:0;border-radius:12px;padding:12px 28px;font-size:16px;margin:6px}}
.unk{{color:#c00;font-size:12px}}
</style><div class=phone>{body}</div>"""

def render_body(text):
    tree = parse(ANSI.sub("", text).replace("\r", "").splitlines())
    return "".join(render(c) for c in tree["children"])


if __name__ == "__main__":
    tree = parse(ANSI.sub("", sys.stdin.read()).replace("\r", "").splitlines())
    sys.stdout.write(PAGE.format(body="".join(render(c) for c in tree["children"])))
