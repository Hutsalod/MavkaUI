#!/usr/bin/env python3
"""mavkac — компілятор підмножини Мавки для UI-застосунків у C (далі clang -> машинний код).
Підтримується: клас (поля, чародія, методи), дія (функції), якщо/інакше, поки, перебрати…як, перервати/перестрибнути,
і/або/не, індексація списків і словників {"к" => v}, вернути,
присвоєння (=, +=, -=), числа, тексти з інтерполяцією %(...), списки, виклики віджетів,
запустити(Клас(...)). Усе інше — зрозуміла помилка з номером рядка.
Використання: mavkac.py застосунок.м -o app.c"""
import re, sys, argparse

KEYWORDS = {"клас", "дія", "якщо", "інакше", "кінець", "вернути", "поки",
            "перебрати", "як", "перервати", "перестрибнути", "продовжити", "і", "або", "не"}
WIDGETS = {"Екран": ("w_screen", 2), "Колонка": ("w_column", 1), "Рядок": ("w_row", 1), "Відступ": ("w_spacer", 1),
           "Текст": ("w_text", 1), "ВеликийТекст": ("w_bigtext", 1), "Кнопка": ("w_button", 2),
           "Прокрутка": ("w_scroll", 1), "Розтягнути": ("w_expanded", 1), "Поля": ("w_padding", 2),
           "Стек": ("w_stack", 1), "Картка": ("w_card", 1), "Поле": ("w_field", 3),
           "Роздільник": ("w_divider", 0), "Перемикач": ("w_switch", 3), "Прапорець": ("w_check", 3),
           "Прогрес": ("w_progress", 1), "Вкладки": ("w_tabs", 3), "Тема": ("w_theme", 2), "Значок": ("w_badge", 1),
           "Перехід": ("w_transition", 3)}

class CompileError(Exception):
    def __init__(self, line, msg): super().__init__(f"рядок {line}: {msg}"); self.line = line

# ---------------- лексер ----------------
def tokenize(src, line0=1):
    toks, i, line, depth = [], 0, line0, 0
    n = len(src)
    def add(kind, val): toks.append((kind, val, line))
    while i < n:
        c = src[i]
        if c == "\n":
            if depth == 0: add("NL", "\n")
            line += 1; i += 1
        elif c in " \t\r": i += 1
        elif src.startswith(";;", i):
            while i < n and src[i] != "\n": i += 1
        elif c.isdigit():
            j = i
            while j < n and (src[j].isdigit() or src[j] == "."): j += 1
            add("NUM", float(src[i:j])); i = j
        elif c.isalpha() or c == "_":
            j = i
            while j < n and (src[j].isalnum() or src[j] == "_"): j += 1
            w = src[i:j]; add("KW" if w in KEYWORDS else "ID", w); i = j
        elif c == '"':
            j, parts, buf = i + 1, [], ""
            while j < n and src[j] != '"':
                if src[j] == "\\" and j + 1 < n: buf += {"н": "\n", "т": "\t"}.get(src[j + 1], src[j + 1]); j += 2
                elif src.startswith("%(", j):
                    k, d = j + 2, 1
                    while k < n and d:
                        d += (src[k] == "(") - (src[k] == ")"); k += 1
                    if buf: parts.append(("S", buf)); buf = ""
                    parts.append(("E", src[j + 2:k - 1])); j = k
                else:
                    if src[j] == "\n": line += 1
                    buf += src[j]; j += 1
            if j >= n: raise CompileError(line, "незакритий текст")
            if buf or not parts: parts.append(("S", buf))
            add("STR", parts); i = j + 1
        else:
            two = src[i:i + 2]
            if two in ("==", "!=", "<=", ">=", "+=", "-=", "=>"): add("OP", two); i += 2
            elif c in "()[],.=+-*/<>{}":
                if c in "([{": depth += 1
                if c in ")]}": depth -= 1
                add("OP", c); i += 1
            else: raise CompileError(line, f"невідомий символ '{c}'")
    toks.append(("EOF", None, line))
    return toks

# ---------------- парсер ----------------
class P:
    def __init__(self, toks): self.t, self.i = toks, 0
    @property
    def cur(self): return self.t[self.i]
    def line(self): return self.cur[2]
    def eat(self, kind=None, val=None):
        k, v, l = self.cur
        if (kind and k != kind) or (val is not None and v != val):
            raise CompileError(l, f"очікувалось {val or kind}, знайдено {v if v is not None else k}")
        self.i += 1; return v
    def is_(self, kind, val=None): return self.cur[0] == kind and (val is None or self.cur[1] == val)
    def skip_nl(self):
        while self.is_("NL"): self.i += 1

    def program(self):
        items = []
        self.skip_nl()
        while not self.is_("EOF"):
            if self.is_("KW", "клас"): items.append(self.klass())
            elif self.is_("KW", "дія"): items.append(self.func())
            else: items.append(self.stmt())
            self.skip_nl()
        return items

    def klass(self):
        line = self.line(); self.eat("KW", "клас"); name = self.eat("ID"); self.eat("NL"); self.skip_nl()
        fields, methods = [], []
        while not self.is_("KW", "кінець"):
            if self.is_("KW", "дія"): methods.append(self.func())
            else:
                fname = self.eat("ID"); default = None
                if self.is_("OP", "="): self.eat(); default = self.expr()
                fields.append((fname, default))
            self.skip_nl()
        self.eat("KW", "кінець")
        return ("class", name, fields, methods, line)

    def func(self):
        line = self.line(); self.eat("KW", "дія"); name = self.eat("ID"); self.eat("OP", "(")
        params = []
        while not self.is_("OP", ")"):
            pn = self.eat("ID"); d = None
            if self.is_("OP", "="): self.eat(); d = self.expr()
            params.append((pn, d))
            if self.is_("OP", ","): self.eat()
        self.eat("OP", ")"); self.eat("NL")
        body = self.block(("кінець",)); self.eat("KW", "кінець")
        return ("func", name, params, body, line)

    def block(self, stops):
        out = []; self.skip_nl()
        while not (self.cur[0] == "KW" and self.cur[1] in stops):
            if self.is_("EOF"): raise CompileError(self.line(), "очікувалось 'кінець'")
            out.append(self.stmt()); self.skip_nl()
        return out

    def stmt(self):
        line = self.line()
        if self.is_("KW", "якщо"):
            self.eat(); cond = self.expr(); self.eat("NL")
            then = self.block(("кінець", "інакше")); other = []
            if self.is_("KW", "інакше"): self.eat(); self.eat("NL"); other = self.block(("кінець",))
            self.eat("KW", "кінець"); return ("if", cond, then, other, line)
        if self.is_("KW", "поки"):
            self.eat(); cond = self.expr(); self.eat("NL")
            body = self.block(("кінець",)); self.eat("KW", "кінець"); return ("while", cond, body, line)
        if self.is_("KW", "перебрати"):
            self.eat(); it = self.expr(); self.eat("KW", "як"); var = self.eat("ID"); self.eat("NL")
            body = self.block(("кінець",)); self.eat("KW", "кінець"); return ("for", it, var, body, line)
        if self.is_("KW", "перервати"): self.eat(); return ("break", line)
        if self.is_("KW", "перестрибнути") or self.is_("KW", "продовжити"): self.eat(); return ("continue", line)   # продовжити — стара назва
        if self.is_("KW", "вернути"):
            self.eat(); e = None if self.is_("NL") or self.is_("KW", "кінець") else self.expr()
            return ("return", e, line)
        e = self.expr()
        if self.is_("OP", "=") or self.is_("OP", "+=") or self.is_("OP", "-="):
            op = self.eat(); rhs = self.expr()
            if op != "=": rhs = ("bin", op[0], e, rhs, line)
            if e[0] == "index": return ("setindex", e[1], e[2], rhs, line)
            return ("assign", e, rhs, line)
        return ("expr", e, line)

    def expr(self): return self.or_()
    def or_(self):
        l = self.and_()
        while self.is_("KW", "або"):
            line = self.line(); self.eat(); l = ("or", l, self.and_(), line)
        return l
    def and_(self):
        l = self.not_()
        while self.is_("KW", "і"):
            line = self.line(); self.eat(); l = ("and", l, self.not_(), line)
        return l
    def not_(self):
        if self.is_("KW", "не"):
            line = self.line(); self.eat(); paren = self.is_("OP", "(")
            operand = self.not_()
            if not paren and operand[0] == "bin" and operand[1] in ("==", "!=", "<", ">", "<=", ">="):
                # у справжній Мавці «не» діє на найближчий вираз: «не а > 10» означало б «(не а) > 10»
                raise CompileError(line, "напишіть «не (а > б)» у дужках: у Мавці «не» не охоплює порівняння")
            return ("not", operand, line)
        return self.cmp()
    def cmp(self):
        l = self.add()
        while self.cur[0] == "OP" and self.cur[1] in ("==", "!=", "<", ">", "<=", ">="):
            line = self.line(); op = self.eat(); l = ("bin", op, l, self.add(), line)
        return l
    def add(self):
        l = self.mul()
        while self.cur[0] == "OP" and self.cur[1] in ("+", "-"):
            line = self.line(); op = self.eat(); l = ("bin", op, l, self.mul(), line)
        return l
    def mul(self):
        l = self.unary()
        while self.cur[0] == "OP" and self.cur[1] in ("*", "/"):
            line = self.line(); op = self.eat(); l = ("bin", op, l, self.unary(), line)
        return l
    def unary(self):
        if self.is_("OP", "-"):
            line = self.line(); self.eat(); return ("bin", "-", ("num", 0.0, line), self.unary(), line)
        return self.postfix()
    def postfix(self):
        e = self.primary()
        while True:
            line = self.line()
            if self.is_("OP", "."): self.eat(); e = ("attr", e, self.eat("ID"), line)
            elif self.is_("OP", "["):
                self.eat(); idx = self.expr(); self.eat("OP", "]"); e = ("index", e, idx, line)
            elif self.is_("OP", "("):
                self.eat(); args = []
                while not self.is_("OP", ")"):
                    args.append(self.expr())
                    if self.is_("OP", ","): self.eat()
                self.eat("OP", ")"); e = ("call", e, args, line)
            else: return e
    def primary(self):
        k, v, line = self.cur
        if k == "NUM": self.eat(); return ("num", v, line)
        if k == "STR":
            self.eat(); parts = []
            for kind, val in v:
                if kind == "S": parts.append(("S", val))
                else:
                    sub = P(tokenize(val, line)); parts.append(("E", sub.expr()))
            return ("str", parts, line)
        if k == "ID": self.eat(); return ("name", v, line)
        if k == "OP" and v == "(":
            self.eat(); e = self.expr(); self.eat("OP", ")"); return e
        if k == "OP" and v == "[":
            self.eat(); items = []
            while not self.is_("OP", "]"):
                items.append(self.expr())
                if self.is_("OP", ","): self.eat()
            self.eat("OP", "]"); return ("list", items, line)
        if k == "OP" and v == "{":
            self.eat(); pairs = []
            while not self.is_("OP", "}"):
                key = self.expr(); self.eat("OP", "=>"); pairs.append((key, self.expr()))
                if self.is_("OP", ","): self.eat()
            self.eat("OP", "}"); return ("dict", pairs, line)
        raise CompileError(line, f"неочікуваний елемент '{v if v is not None else k}'")

# ---------------- генератор C ----------------
class Gen:
    def __init__(self, items):
        self.items = items; self.names = {}; self.out = []
        self.classes = {}; self.funcs = {}; self.app = None
    def m(self, name):  # ASCII-ім'я для C
        if name not in self.names: self.names[name] = f"n{len(self.names)}"
        return self.names[name]
    def cstr(self, s):
        return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'

    def run(self):
        for it in self.items:
            if it[0] == "class": self.classes[it[1]] = it
            elif it[0] == "func": self.funcs[it[1]] = it
        out = ['#include "mavka_rt.h"', '#include "app_api.h"', ""]
        for cn, c in self.classes.items():
            out.append(f"typedef struct {{ " + " ".join(f"MV f_{self.m(f)};" for f, _ in c[2]) + f" }} C_{self.m(cn)};  /* {cn} */")
        # прототипи
        protos = []
        for cn, c in self.classes.items():
            for meth in c[3]:
                protos.append(self.sig(cn, meth) + ";")
        for fn, f in self.funcs.items(): protos.append(self.sig(None, f) + ";")
        out += protos + [""]
        for cn, c in self.classes.items():
            for meth in c[3]: out.append(self.func_body(cn, meth))
        for fn, f in self.funcs.items(): out.append(self.func_body(None, f))
        for it in self.items:
            if it[0] in ("class", "func"): continue
            self.top_stmt(it)
        if not self.app: raise CompileError(1, "не знайдено виклику запустити(Клас(...))")
        out.append(self.glue())
        return "\n".join(out) + "\n"

    def fname(self, cn, f):
        if f[1] == "чародія": return f"C_{self.m(cn)}_init"
        return (f"C_{self.m(cn)}_{self.m(f[1])}" if cn else f"fn_{self.m(f[1])}")
    def sig(self, cn, f):
        ps = [f"MV p_{self.m(p)}" for p, _ in f[2]]
        if cn: return f"static MV {self.fname(cn, f)}(C_{self.m(cn)} *self{''.join(', ' + p for p in ps)})"
        return f"static MV {self.fname(cn, f)}({', '.join(ps) or 'void'})"

    def func_body(self, cn, f):
        self.cur_class, self.locals, self.params = cn, set(), {p for p, _ in f[2]}
        body = []
        for s in f[3]: body.append(self.stmt(s, 1))
        decl = "".join(f"  MV v_{self.m(l)} = mv_nil();\n" for l in sorted(self.locals))
        return self.sig(cn, f) + " {\n" + decl + "".join(body) + "  return mv_nil();\n}\n"

    def ind(self, d): return "  " * d
    def stmt(self, s, d):
        k = s[0]; i = self.ind(d)
        if k == "return": return f"{i}return {self.e(s[1]) if s[1] else 'mv_nil()'};\n"
        if k == "expr": return f"{i}(void)({self.e(s[1])});\n"
        if k == "assign":
            t = s[1]; rhs = self.e(s[2])
            if t[0] == "attr" and t[1] == ("name", "я", t[1][2]) :
                return f"{i}mv_set(&self->f_{self.field(t[2], t[3])}, {rhs});\n"
            if t[0] == "name":
                if t[1] in self.params: return f"{i}p_{self.m(t[1])} = {rhs};\n"
                self.locals.add(t[1]); return f"{i}v_{self.m(t[1])} = {rhs};\n"
            raise CompileError(s[3], "присвоїти можна лише полю 'я.поле' або змінній")
        if k == "if":
            r = f"{i}if (mv_truthy({self.e(s[1])})) {{\n" + "".join(self.stmt(x, d + 1) for x in s[2]) + f"{i}}}"
            if s[3]: r += " else {\n" + "".join(self.stmt(x, d + 1) for x in s[3]) + f"{i}}}"
            return r + "\n"
        if k == "while":
            return f"{i}while (mv_truthy({self.e(s[1])})) {{\n" + "".join(self.stmt(x, d + 1) for x in s[2]) + f"{i}}}\n"
        if k == "for":
            self.tmp = getattr(self, "tmp", 0) + 1; n = self.tmp; var = s[2]
            if var in self.params: tgt = f"p_{self.m(var)}"
            else: self.locals.add(var); tgt = f"v_{self.m(var)}"
            return (f"{i}{{\n{i}  MvList *l_{n} = mv_iter({self.e(s[1])});\n"
                    f"{i}  for (int i_{n} = 0; i_{n} < l_{n}->n; i_{n}++) {{\n{i}    {tgt} = l_{n}->a[i_{n}];\n"
                    + "".join(self.stmt(x, d + 2) for x in s[3]) + f"{i}  }}\n{i}}}\n")
        if k == "break": return f"{i}break;\n"
        if k == "continue": return f"{i}continue;\n"
        if k == "setindex": return f"{i}mv_setindex({self.e(s[1])}, {self.e(s[2])}, {self.e(s[3])});\n"
        raise CompileError(s[-1], "непідтримувана інструкція")

    def field(self, name, line):
        c = self.classes[self.cur_class]
        if name not in [f for f, _ in c[2]]: raise CompileError(line, f"у класі {self.cur_class} немає поля '{name}'")
        return self.m(name)

    def args(self, params, args, line, what):
        full = list(args)
        for p, dflt in params[len(args):]:
            if dflt is None: raise CompileError(line, f"{what}: не вистачає аргументу '{p}'")
            full.append(dflt)
        if len(args) > len(params): raise CompileError(line, f"{what}: забагато аргументів")
        return ", ".join(self.e(a) for a in full)

    def e(self, x):
        k = x[0]
        if k == "num": return f"mv_num({x[1]!r})"
        if k == "str":
            parts = x[1]
            if len(parts) == 1 and parts[0][0] == "S": return f"mv_str({self.cstr(parts[0][1])})"
            return f"mv_cat({len(parts)}, " + ", ".join(f"mv_str({self.cstr(v)})" if t == "S" else self.e(v) for t, v in parts) + ")"
        if k == "name":
            n = x[1]
            if n in self.params: return f"p_{self.m(n)}"
            if n in self.locals: return f"v_{self.m(n)}"
            if n == "недійсне": return "mv_nil()"
            if n == "дійсне": return "mv_num(1)"
            if n == "хиба": return "mv_num(0)"
            raise CompileError(x[2], f"невідоме ім'я '{n}'")
        if k == "attr":
            if x[1][0] == "name" and x[1][1] == "я": return f"self->f_{self.field(x[2], x[3])}"
            if x[2] == "довжина": return f"mv_len({self.e(x[1])})"      # текст — у байтах Дієкоду, як у Машині Мавки
            raise CompileError(x[3], "властивості дозволені лише для 'я' та 'довжина'")
        if k in ("and", "or"):
            self.tmp = getattr(self, "tmp", 0) + 1; n = self.tmp
            a, b = self.e(x[1]), self.e(x[2])
            pick = f"mv_truthy(t_{n}) ? {b} : t_{n}" if k == "and" else f"mv_truthy(t_{n}) ? t_{n} : {b}"
            return f"({{ MV t_{n} = {a}; {pick}; }})"
        if k == "not": return f"mv_bool(!mv_truthy({self.e(x[1])}))"
        if k == "index": return f"mv_index({self.e(x[1])}, {self.e(x[2])})"
        if k == "dict": return f"mv_dict({len(x[1])}" + "".join(f", {self.e(a)}, {self.e(b)}" for a, b in x[1]) + ")"
        if k == "list": return f"mv_list({len(x[1])}" + "".join(", " + self.e(i) for i in x[1]) + ")"
        if k == "bin":
            op, a, b = x[1], self.e(x[2]), self.e(x[3])
            f = {"+": "mv_add", "-": "mv_sub", "*": "mv_mul", "/": "mv_div"}.get(op)
            if f: return f"{f}({a}, {b})"
            if op == "==": return f"mv_bool(mv_eq({a}, {b}))"
            if op == "!=": return f"mv_bool(!mv_eq({a}, {b}))"
            return f"mv_bool(mv_cmp({a}, {b}) {op} 0)"
        if k == "call":
            fn = x[1]
            if fn[0] == "name":
                n = fn[1]
                if n in WIDGETS:
                    cname, cnt = WIDGETS[n]
                    if n == "Текст" and 2 <= len(x[2]) <= 4:      # Текст(рядок, розмір [, жирний [, колір]])
                        extra = [self.e(a) for a in x[2][1:]] + ["mv_nil()"] * (3 - len(x[2][1:]))
                        return f"w_text_style({self.e(x[2][0])}, {', '.join(extra)})"
                    if n == "Екран" and len(x[2]) == 3: cname, cnt = "w_screen3", 3
                    if n == "Кнопка" and len(x[2]) == 3: cname, cnt = "w_button3", 3        # (напис, подія, колір)
                    if n == "Перехід" and len(x[2]) == 4: cname, cnt = "w_transition4", 4      # (вид, ключ, дитина, мс)
                    if n in ("Колонка", "Рядок") and len(x[2]) == 4:      # з вирівнюванням: (діти, головна, поперечна, проміжок)
                        cname, cnt = cname + "4", 4
                    if len(x[2]) != cnt: raise CompileError(x[3], f"{n} приймає {cnt} аргумент(и)")
                    return f"{cname}({', '.join(self.e(a) for a in x[2])})"
                if n in self.funcs: return f"{self.fname(None, self.funcs[n])}({self.args(self.funcs[n][2], x[2], x[3], n)})"
                raise CompileError(x[3], f"невідома функція '{n}'")
            if fn[0] == "attr" and fn[1] == ("name", "я", fn[1][2]):
                meths = {m[1]: m for m in self.classes[self.cur_class][3]}
                if fn[2] not in meths: raise CompileError(x[3], f"немає методу '{fn[2]}'")
                a = self.args(meths[fn[2]][2], x[2], x[3], fn[2])
                return f"{self.fname(self.cur_class, meths[fn[2]])}(self{', ' + a if a else ''})"
            if fn[0] == "attr" and fn[2] == "зріз" and len(x[2]) in (1, 2):   # текст.зріз(від [, до]) за Дієкодом
                to = self.e(x[2][1]) if len(x[2]) == 2 else "mv_nil()"
                return f"mv_slice({self.e(fn[1])}, {self.e(x[2][0])}, {to})"
            if fn[0] == "attr" and fn[2] == "додати" and len(x[2]) == 1:   # список.додати(елемент)
                return f"mv_push({self.e(fn[1])}, {self.e(x[2][0])})"
            raise CompileError(x[3], "непідтримуваний виклик")
        raise CompileError(x[-1], "непідтримуваний вираз")

    def top_stmt(self, s):
        if s[0] == "expr" and s[1][0] == "call" and s[1][1] == ("name", "запустити", s[1][1][2]):
            args = s[1][2]
            if len(args) != 1 or args[0][0] != "call" or args[0][1][0] != "name" or args[0][1][1] not in self.classes:
                raise CompileError(s[2], "запустити(...) очікує створення класу: запустити(Клас(...))")
            self.app = (args[0][1][1], args[0][2], s[2]); return
        raise CompileError(s[-1], "на верхньому рівні дозволені лише клас, дія та запустити(Клас(...))")

    def glue(self):
        cn, args, line = self.app; c = self.classes[cn]; self.cur_class = cn; self.locals, self.params = set(), set()
        meths = {m[1]: m for m in c[3]}
        for need in ("будувати", "при_події"):
            if need not in meths: raise CompileError(c[4], f"клас {cn} має мати метод '{need}'")
        init = meths.get("чародія"); cc = f"C_{self.m(cn)}"
        init_call = ""
        if init:
            a = self.args(init[2], args, line, cn)
            sep = ", " if a else ""
            init_call = f"  {self.fname(cn, init)}(&app_self{sep}{a});\n"
        defaults = "".join(f"  mv_set(&app_self.f_{self.m(f)}, {self.e(d)});\n" for f, d in c[2] if d is not None)
        if 'при_тексті' in meths:
            text_glue = (f"void app_event_text(const char *ev, const char *t) {{\n  mv_arena_reset();\n"
                         f"  {self.fname(cn, meths['при_тексті'])}(&app_self, mv_str(ev), mv_str(t));\n}}\n")
        else:
            text_glue = "void app_event_text(const char *ev, const char *t) { (void)ev; (void)t; }\n"
        return (f"static {cc} app_self;\n"
                f"void app_init(void) {{\n  memset(&app_self, 0, sizeof app_self);\n{defaults}{init_call}}}\n"
                f"void app_event(const char *ev) {{\n  mv_arena_reset();\n  {self.fname(cn, meths['при_події'])}(&app_self, mv_str(ev));\n}}\n"
                f"{text_glue}"
                f"MuiNode *app_build(void) {{\n  mv_arena_reset();\n  MV r = {self.fname(cn, meths['будувати'])}(&app_self);\n"
                f"  if (r.t != MV_NODE) mv_fail(\"будувати() має повертати віджет\");\n  return (MuiNode *)r.p;\n}}\n")

def compile_source(src):
    items = P(tokenize(src)).program()
    return Gen(items).run()

if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("src"); ap.add_argument("-o", required=True)
    a = ap.parse_args()
    try:
        c = compile_source(open(a.src, encoding="utf-8").read())
    except CompileError as e:
        print(f"{a.src}: помилка компіляції, {e}", file=sys.stderr); sys.exit(1)
    open(a.o, "w", encoding="utf-8").write(c)
    print(f"{a.src} -> {a.o}")
