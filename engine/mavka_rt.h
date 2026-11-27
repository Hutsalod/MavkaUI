// Runtime для скомпільованих застосунків MavkaUI (header-only).
#ifndef MAVKA_RT_H
#define MAVKA_RT_H
#include "mavkaui.h"
#include "dyiekod.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { MV_NIL, MV_NUM, MV_STR, MV_NODE, MV_LIST, MV_DICT } MvTag;
typedef struct { MvTag t; double n; const char *s; void *p; } MV;
typedef struct { int n, cap; MV *a; } MvList;

// Арена тимчасових значень. Скидається на початку app_event/app_build.
// Поля, що тримають текст, копіюються в купу (mv_own).
static void *mv_blocks[65536]; static int mv_nblocks = 0;
static void *mv_alloc(size_t sz) {
  void *p = malloc(sz ? sz : 1);
  if (mv_nblocks < 65536) mv_blocks[mv_nblocks++] = p;
  return p;
}
static void mv_arena_reset(void) { for (int i = 0; i < mv_nblocks; i++) free(mv_blocks[i]); mv_nblocks = 0; }

static void mv_fail(const char *msg) { fprintf(stderr, "Помилка Мавки: %s\n", msg); abort(); }

static MV mv_nil(void) { MV v = {MV_NIL, 0, NULL, NULL}; return v; }
static MV mv_num(double n) { MV v = {MV_NUM, n, NULL, NULL}; return v; }
static MV mv_str(const char *s) { MV v = {MV_STR, 0, s, NULL}; return v; }

static MV mv_own(MV v) {  // для значень, що живуть у полях об'єктів
  if (v.t == MV_STR) { v.s = strdup(v.s); }
  return v;
}

static void mv_set(MV *slot, MV v) {  // присвоєння полю: копія нового значення, старий рядок звільняється
  MV n = mv_own(v);
  if (slot->t == MV_STR && slot->s) free((void *)slot->s);
  *slot = n;
}

static const char *mv_fmt(MV v) {
  char buf[64];
  switch (v.t) {
  case MV_STR: return v.s;
  case MV_NUM: snprintf(buf, sizeof buf, "%.15g", v.n); { char *r = mv_alloc(strlen(buf) + 1); strcpy(r, buf); return r; }
  case MV_NIL: return "недійсне";
  default: return "<предмет>";
  }
}

static MV mv_cat(int n, ...) {  // інтерполяція: склеює текстові подання
  va_list ap; MV parts[32]; size_t total = 1;
  if (n > 32) mv_fail("забагато частин в інтерполяції");
  va_start(ap, n);
  for (int i = 0; i < n; i++) { parts[i] = va_arg(ap, MV); total += strlen(mv_fmt(parts[i])); }
  va_end(ap);
  char *r = mv_alloc(total); r[0] = 0;
  for (int i = 0; i < n; i++) strcat(r, mv_fmt(parts[i]));
  return mv_str(r);
}

static MV mv_add(MV a, MV b) {
  if (a.t == MV_NUM && b.t == MV_NUM) return mv_num(a.n + b.n);
  if (a.t == MV_STR && b.t == MV_STR) {
    char *r = mv_alloc(strlen(a.s) + strlen(b.s) + 1); strcpy(r, a.s); strcat(r, b.s); return mv_str(r);
  }
  mv_fail("додавання: очікуються два числа або два тексти");
  return mv_nil();
}
static MV mv_sub(MV a, MV b) { if (a.t != MV_NUM || b.t != MV_NUM) mv_fail("віднімання: очікуються числа"); return mv_num(a.n - b.n); }
static MV mv_mul(MV a, MV b) { if (a.t != MV_NUM || b.t != MV_NUM) mv_fail("множення: очікуються числа"); return mv_num(a.n * b.n); }
static MV mv_div(MV a, MV b) { if (a.t != MV_NUM || b.t != MV_NUM) mv_fail("ділення: очікуються числа"); return mv_num(a.n / b.n); }

static int mv_eq(MV a, MV b) {
  if (a.t != b.t) return 0;
  if (a.t == MV_NUM) return a.n == b.n;
  if (a.t == MV_STR) return !strcmp(a.s, b.s);
  if (a.t == MV_NIL) return 1;
  return a.p == b.p;
}
static int mv_cmp(MV a, MV b) { if (a.t != MV_NUM || b.t != MV_NUM) mv_fail("порівняння: очікуються числа"); return a.n < b.n ? -1 : (a.n > b.n ? 1 : 0); }
static MV mv_bool(int b) { return mv_num(b ? 1 : 0); }
static int mv_truthy(MV v) {
  switch (v.t) { case MV_NUM: return v.n != 0; case MV_STR: return v.s[0] != 0; case MV_NIL: return 0; default: return 1; }
}

static MV mv_list(int n, ...) {
  MvList *l = mv_alloc(sizeof *l); l->n = n; l->cap = n ? n : 1; l->a = mv_alloc(sizeof(MV) * l->cap);
  va_list ap; va_start(ap, n); for (int i = 0; i < n; i++) l->a[i] = va_arg(ap, MV); va_end(ap);
  MV v = {MV_LIST, 0, NULL, l}; return v;
}

// Словник {"к" => значення}: пари у двох масивах; пошук лінійний (для UI-даних цього досить).
typedef struct { int n, cap; MV *k, *v; } MvDict;
static MV mv_dict(int n, ...) {
  MvDict *d = mv_alloc(sizeof *d); d->n = n; d->cap = n ? n : 1; d->k = mv_alloc(sizeof(MV) * d->cap); d->v = mv_alloc(sizeof(MV) * d->cap);
  va_list ap; va_start(ap, n); for (int i = 0; i < n; i++) { d->k[i] = va_arg(ap, MV); d->v[i] = va_arg(ap, MV); } va_end(ap);
  MV m = {MV_DICT, 0, NULL, d}; return m;
}
// Тексти: зберігаються як UTF-8, а довжина, індекс і зріз рахуються за Дієкодом — як у Машині Мавки.
static MV mv_text_index(MV c, MV i) {   // текст[п] -> код Дієкоду (число) або недійсне
  if (i.t != MV_NUM) return mv_nil();
  size_t n; unsigned char *k = dk_from_utf8(c.s, &n); if (!k) return mv_nil();
  int p = (int)i.n; MV r = (p >= 0 && (size_t)p < n) ? mv_num(k[p]) : mv_nil();
  free(k); return r;
}
static MV mv_len(MV c) {                // довжина: текст — у байтах Дієкоду, список і словник — кількість
  if (c.t == MV_STR) return mv_num((double)dk_length(c.s));
  if (c.t == MV_LIST) return mv_num(((MvList *)c.p)->n);
  if (c.t == MV_DICT) return mv_num(((MvDict *)c.p)->n);
  mv_fail("довжина: очікується текст, список або словник"); return mv_nil();
}
static MV mv_slice(MV c, MV from, MV to) {   // текст.зріз(від, до): за позиціями Дієкоду, як Текст.зріз у Машині
  if (c.t != MV_STR) mv_fail("зріз: очікується текст");
  size_t n; unsigned char *k = dk_from_utf8(c.s, &n); if (!k) return mv_str("");
  double f = from.t == MV_NUM ? from.n : 0, t = to.t == MV_NUM ? to.n : (double)n;
  if (f < 0) f = 0;
  if (t < 0) t = 0;
  if (t > (double)n) t = (double)n;
  if (f >= (double)n || f >= t) { free(k); return mv_str(""); }
  char *u = dk_to_utf8(k + (size_t)f, (size_t)t - (size_t)f); free(k);
  char *r = mv_alloc(strlen(u) + 1); strcpy(r, u); free(u);
  return mv_str(r);
}
// Індексація: список[число] (поза межами -> недійсне), словник[ключ] (немає ключа -> недійсне),
// текст[число] -> код Дієкоду
static MV mv_index(MV c, MV i) {
  if (c.t == MV_STR) return mv_text_index(c, i);
  if (c.t == MV_LIST) {
    MvList *l = c.p; if (i.t != MV_NUM) mv_fail("індекс списку має бути числом");
    int k = (int)i.n; return (k >= 0 && k < l->n) ? l->a[k] : mv_nil();
  }
  if (c.t == MV_DICT) { MvDict *d = c.p; for (int k = 0; k < d->n; k++) if (mv_eq(d->k[k], i)) return d->v[k]; return mv_nil(); }
  mv_fail("індексація: очікується список або словник"); return mv_nil();
}
static void mv_setindex(MV c, MV i, MV v) {
  if (c.t == MV_LIST) {
    MvList *l = c.p; if (i.t != MV_NUM || (int)i.n < 0 || (int)i.n >= l->n) mv_fail("індекс списку поза межами");
    l->a[(int)i.n] = v; return;
  }
  if (c.t == MV_DICT) {
    MvDict *d = c.p;
    for (int k = 0; k < d->n; k++) if (mv_eq(d->k[k], i)) { d->v[k] = v; return; }
    if (d->n == d->cap) {
      int nc = d->cap * 2; MV *nk = mv_alloc(sizeof(MV) * nc), *nv = mv_alloc(sizeof(MV) * nc);
      memcpy(nk, d->k, sizeof(MV) * d->n); memcpy(nv, d->v, sizeof(MV) * d->n); d->k = nk; d->v = nv; d->cap = nc;
    }
    d->k[d->n] = i; d->v[d->n++] = v; return;
  }
  mv_fail("присвоєння за індексом: очікується список або словник");
}
// Для перебрати: список -> сам список; словник -> список його ключів
static MvList *mv_iter(MV c) {
  if (c.t == MV_LIST) return c.p;
  if (c.t == MV_DICT) { MvDict *d = c.p; MV *a = mv_alloc(sizeof(MV) * (d->n ? d->n : 1)); memcpy(a, d->k, sizeof(MV) * d->n);
    MvList *l = mv_alloc(sizeof *l); l->n = d->n; l->cap = d->n; l->a = a; return l; }
  mv_fail("перебрати: очікується список або словник"); return NULL;
}

static MV mv_push(MV list, MV item) {   // список.додати(елемент)
  if (list.t != MV_LIST) mv_fail("додати: очікується список");
  MvList *l = list.p;
  if (l->n == l->cap) {
    int nc = l->cap * 2; MV *na = mv_alloc(sizeof(MV) * nc);
    memcpy(na, l->a, sizeof(MV) * l->n); l->a = na; l->cap = nc;
  }
  l->a[l->n++] = item;
  return list;
}

// ---------- віджети ----------
static MV mv_node(MuiNode *n) { MV v = {MV_NODE, 0, NULL, n}; return v; }
static MV mv_node_with(const char *kind, MV arg, const char *event, MV children) {
  MuiNode *n = mui_node_new(kind, arg.t == MV_NIL ? "" : mv_fmt(arg), event);
  if (children.t == MV_LIST) {
    MvList *l = children.p;
    for (int i = 0; i < l->n; i++) { if (l->a[i].t != MV_NODE) mv_fail("дитина віджета має бути віджетом"); mui_node_add(n, l->a[i].p); }
  } else if (children.t == MV_NODE) mui_node_add(n, children.p);
  return mv_node(n);
}
static MV w_screen(MV title, MV child) { return mv_node_with("екран", title, "", mv_list(1, child)); }
static MV w_screen3(MV title, MV child, MV back) { return mv_node_with("екран", title, mv_fmt(back), mv_list(1, child)); }
// Вкладки(підписи, активна, подія): підписи "А|Б|В", подія надсилається як подія+номер ("вкладка0")
static MV w_tabs(MV labels, MV active, MV event) {
  const char *l = mv_fmt(labels); char num[32]; snprintf(num, sizeof num, "%d", (int)(active.t == MV_NUM ? active.n : 0));
  size_t n = strlen(l) + strlen(num) + 2; char *a = mv_alloc(n); snprintf(a, n, "%s\x1f%s", l, num);
  return mv_node_with("вкладки", mv_str(a), mv_fmt(event), mv_nil());
}
static MV w_column(MV children) { return mv_node_with("колонка", mv_nil(), "", children); }
static MV w_row(MV children) { return mv_node_with("рядок", mv_nil(), "", children); }
// з вирівнюванням: головна вісь, поперечна вісь, проміжок -> arg "головна,поперечна,проміжок"
static MV mv_flex_arg(MV m, MV c, MV g) {
  const char *a = m.t == MV_NIL ? "" : mv_fmt(m), *b = c.t == MV_NIL ? "" : mv_fmt(c), *d = g.t == MV_NIL ? "" : mv_fmt(g);
  size_t n = strlen(a) + strlen(b) + strlen(d) + 3; char *o = mv_alloc(n); snprintf(o, n, "%s,%s,%s", a, b, d);
  return mv_str(o);
}
static MV w_column4(MV ch, MV m, MV c, MV g) { return mv_node_with("колонка", mv_flex_arg(m, c, g), "", ch); }
static MV w_row4(MV ch, MV m, MV c, MV g) { return mv_node_with("рядок", mv_flex_arg(m, c, g), "", ch); }
static MV w_spacer(MV size) { return mv_node_with("відступ", size, "", mv_nil()); }
static MV w_text(MV s) { return mv_node_with("текст", s, "", mv_nil()); }
static MV w_bigtext(MV s) { return mv_node_with("великий_текст", s, "", mv_nil()); }
static MV w_scroll(MV children) { return mv_node_with("прокрутка", mv_nil(), "", children); }
static MV w_expanded(MV child) { return mv_node_with("розтягнути", mv_nil(), "", child); }
static MV w_padding(MV size, MV child) { return mv_node_with("поля", size, "", child); }
// Тема("темна"|"світла", дитина) — обгортка: задає палітру для всього, що всередині
static MV w_theme(MV mode, MV child) { return mv_node_with("тема", mode, "", mv_list(1, child)); }
// Перехід(вид, ключ, дитина [, мс]) — анімація перемикання між вікнами: коли ключ змінюється, старий вміст
// виїжджає, а новий заїжджає. Види: згасання, зсув, зсув_назад, карусель, карусель_назад, знизу, знизу_назад,
// підйом, без. arg = "вид\x1fмс\x1fключ"
static MV w_transition4(MV kind, MV key, MV child, MV ms) {
  const char *k = kind.t == MV_NIL ? "" : mv_fmt(kind), *c = key.t == MV_NIL ? "" : mv_fmt(key);
  double d = ms.t == MV_NUM ? ms.n : 300;
  size_t n = strlen(k) + strlen(c) + 32; char *a = mv_alloc(n); snprintf(a, n, "%s\x1f%g\x1f%s", k, d, c);
  return mv_node_with("перехід", mv_str(a), "", mv_list(1, child));
}
static MV w_transition(MV kind, MV key, MV child) { return w_transition4(kind, key, child, mv_nil()); }
// Текст(рядок, розмір [, жирний [, "#RRGGBB"]]) — стиль у event: "розмір,вага,#колір"
static MV w_text_style(MV s, MV size, MV bold, MV color) {
  char buf[64]; snprintf(buf, sizeof buf, "%g,%s,%s", size.t == MV_NUM ? size.n : 0.0,
                         bold.t == MV_NIL ? "" : (mv_truthy(bold) ? "1" : "0"), color.t == MV_STR ? color.s : "");
  char *ev = mv_alloc(strlen(buf) + 1); strcpy(ev, buf);
  return mv_node_with("текст", s, ev, mv_nil());
}
static MV w_stack(MV children) { return mv_node_with("стек", mv_nil(), "", children); }
static MV w_card(MV child) { return mv_node_with("картка", mv_nil(), "", child); }
// Поле(підказка, значення, подія): arg = "підказка\x1fзначення"
static MV w_field(MV hint, MV value, MV event) {
  const char *h = hint.t == MV_NIL ? "" : mv_fmt(hint), *v = value.t == MV_NIL ? "" : mv_fmt(value);
  size_t n = strlen(h) + strlen(v) + 2; char *a = mv_alloc(n); snprintf(a, n, "%s\x1f%s", h, v);
  return mv_node_with("поле", mv_str(a), mv_fmt(event), mv_nil());
}
static MV w_divider(void) { return mv_node_with("роздільник", mv_nil(), "", mv_nil()); }
static MV w_progress(MV v) { return mv_node_with("прогрес", v, "", mv_nil()); }
static MV w_badge(MV t) { return mv_node_with("значок", t, "", mv_nil()); }
// Перемикач/Прапорець(підпис, увімкнено, подія): arg = "підпис\x1f0|1"
static MV mv_toggle(const char *kind, MV label, MV on, MV event) {
  const char *l = label.t == MV_NIL ? "" : mv_fmt(label);
  size_t n = strlen(l) + 3; char *a = mv_alloc(n); snprintf(a, n, "%s\x1f%c", l, mv_truthy(on) ? '1' : '0');
  return mv_node_with(kind, mv_str(a), mv_fmt(event), mv_nil());
}
static MV w_switch(MV l, MV on, MV ev) { return mv_toggle("перемикач", l, on, ev); }
static MV w_check(MV l, MV on, MV ev) { return mv_toggle("прапорець", l, on, ev); }
static MV w_button(MV label, MV event) { return mv_node_with("кнопка", label, mv_fmt(event), mv_nil()); }
// Кнопка(напис, подія, "#RRGGBB") — власний колір фону
static MV w_button3(MV label, MV event, MV color) {
  const char *l = label.t == MV_NIL ? "" : mv_fmt(label), *c = color.t == MV_NIL ? "" : mv_fmt(color);
  size_t n = strlen(l) + strlen(c) + 4; char *a = mv_alloc(n); snprintf(a, n, "%s\x1f%s", l, c);
  return mv_node_with("кнопка", mv_str(a), mv_fmt(event), mv_nil());
}

#endif
