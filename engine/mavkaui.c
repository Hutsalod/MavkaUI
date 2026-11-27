#include "mavkaui.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef enum { K_SCREEN, K_COLUMN, K_ROW, K_SPACER, K_TEXT, K_BIGTEXT, K_BUTTON, K_SCROLL, K_EXPANDED, K_PADDING, K_STACK, K_CARD, K_FIELD, K_DIVIDER, K_SWITCH, K_CHECK, K_PROGRESS, K_BADGE, K_TABS, K_THEME, K_TRANSITION, K_UNKNOWN } Kind;

typedef struct Node {
  Kind kind;
  char *arg;    // текст або заголовок
  char *event;  // для кнопки
  struct Node **ch; int nch;
  float x, y, w, h;  // позиція відносно батька і розмір (результат layout)
  // інкрементальність
  int needs_layout, changed, painted;
  float cminw, cmaxw, cminh, cmaxh;   // обмеження останнього layout
  float ax, ay, aw, ah;               // абсолютний прямокутник останнього малювання
  float scroll_y, content_h;          // для прокрутки
  char *hintbuf;                      // підказка текстового поля
  float disp; int ainit;              // анімована величина (перемикач, прогрес)
  float trans; int dir;               // перехід екрана: залишок 1→0, напрямок +1 (вхід справа) / -1
  char *evbuf; int active;            // вкладки: подія з номером і активна вкладка
  char *wbuf; int *loff; int nlines; float line_h;   // перенесений текст: рядки в одному буфері
  struct Node *ghost; float tdur;                    // перехід між вікнами: знімок старого вмісту й тривалість, мс
  uint32_t bg;                                       // власний колір фону кнопки (0 — колір теми)
} Node;

// ---------- теми ----------
typedef struct {
  uint32_t bg, text, hint, primary, on_primary, appbar, title, surface, divider,
           track_off, track, field_border, field_bg, tabbar, tab_off, badge, badge_text;
} Pal;
static const Pal PAL_LIGHT = {0xFFFFFFFF, 0xFF000000, 0xFF8A94A6, 0xFF0057B7, 0xFFFFFFFF, 0xFF0057B7, 0xFFFFD700, 0xFFE8EEF7,
                              0xFFD0D7E2, 0xFFB8C0CC, 0xFFE1E6EE, 0xFF8896AB, 0xFFFFFFFF, 0xFFF3F5F9, 0xFF5A6578, 0xFFFFD700, 0xFF1A1A1A};
static const Pal PAL_DARK  = {0xFF0F1623, 0xFFE8EEF7, 0xFF7B879C, 0xFF3B82F6, 0xFFFFFFFF, 0xFF0B2A5B, 0xFFFFD700, 0xFF1B263B,
                              0xFF2A3650, 0xFF3A465E, 0xFF27324A, 0xFF4A5875, 0xFF141C2B, 0xFF121A29, 0xFF8A97B0, 0xFFFFD700, 0xFF1A1A1A};

struct MuiEngine {
  const Pal *pal;
  MuiMeasureFn measure; void *user;
  Node *root;
  MuiCmd *cmds; size_t ncmds, cap;
  float width, height;
  int has_dirty; float dx0, dy0, dx1, dy1;   // брудний прямокутник
  int laid_out;                                // скільки вузлів реально перераховано
  float alpha;                                 // множник прозорості для малювання (згасання переходу)
  int trans_depth;                             // >0 під час reconcile всередині Переходу
};

static void dirty_add(MuiEngine *e, float x, float y, float w, float h) {
  if (!e->has_dirty) { e->dx0 = x; e->dy0 = y; e->dx1 = x + w; e->dy1 = y + h; e->has_dirty = 1; return; }
  if (x < e->dx0) e->dx0 = x;
  if (y < e->dy0) e->dy0 = y;
  if (x + w > e->dx1) e->dx1 = x + w;
  if (y + h > e->dy1) e->dy1 = y + h;
}

static char *mui_dup(const char *s, size_t n) { char *p = malloc(n + 1); memcpy(p, s, n); p[n] = 0; return p; }

static Kind kind_of(const char *s, size_t n) {
  struct { const char *name; Kind k; } t[] = {
    {"екран", K_SCREEN}, {"колонка", K_COLUMN}, {"рядок", K_ROW}, {"відступ", K_SPACER},
    {"текст", K_TEXT}, {"великий_текст", K_BIGTEXT}, {"кнопка", K_BUTTON},
    {"прокрутка", K_SCROLL}, {"розтягнути", K_EXPANDED}, {"поля", K_PADDING},
    {"стек", K_STACK}, {"картка", K_CARD}, {"поле", K_FIELD},
    {"роздільник", K_DIVIDER}, {"перемикач", K_SWITCH}, {"прапорець", K_CHECK}, {"прогрес", K_PROGRESS}, {"значок", K_BADGE}, {"вкладки", K_TABS}, {"тема", K_THEME}, {"перехід", K_TRANSITION}};
  for (size_t i = 0; i < sizeof t / sizeof *t; i++)
    if (strlen(t[i].name) == n && !memcmp(t[i].name, s, n)) return t[i].k;
  return K_UNKNOWN;
}

static void node_free(Node *n) {
  if (!n) return;
  for (int i = 0; i < n->nch; i++) node_free(n->ch[i]);
  free(n->ch); free(n->arg); free(n->event); free(n->hintbuf); free(n->wbuf); free(n->loff); free(n->evbuf); node_free(n->ghost); free(n);
}

static void add_child(Node *p, Node *c) {
  p->ch = realloc(p->ch, sizeof(Node *) * (p->nch + 1));
  p->ch[p->nch++] = c;
}

// ---------- розбір ----------
// У текстовому форматі (режим VM) складені аргументи розділяються "^^"; рушій зберігає їх з \x1f:
//   перемикач/прапорець "підпис^^0|1", вкладки "а|б|в^^активна" — останній роздільник;
//   поле "підказка^^значення" — перший; перехід "вид^^мс^^ключ" — перші два.
// Кнопка("напис^^#RRGGBB"): колір виносимо з тексту в bg
static void button_color(Node *n) {
  if (n->kind != K_BUTTON || !n->arg) return;
  char *p = strchr(n->arg, '\x1f'); if (!p) return;
  if (p[1] == '#') n->bg = 0xFF000000u | (uint32_t)strtoul(p + 2, NULL, 16);
  *p = 0;
}
static void text_separators(Node *n) {
  int count = n->kind == K_FIELD || n->kind == K_BUTTON ? 1 : n->kind == K_TRANSITION ? 2 : 0, last = n->kind == K_SWITCH || n->kind == K_CHECK || n->kind == K_TABS;
  if (!count && !last) return;
  char *a = n->arg;
  if (last) {
    char *p = NULL;
    for (char *q = strstr(a, "^^"); q; q = strstr(q + 1, "^^")) p = q;
    if (p) { *p = '\x1f'; memmove(p + 1, p + 2, strlen(p + 2) + 1); }
    return;
  }
  for (int k = 0; k < count; k++) {
    char *p = strstr(a, "^^"); if (!p) return;
    *p = '\x1f'; memmove(p + 1, p + 2, strlen(p + 2) + 1); a = p + 1;
  }
}

static Node *parse(const char *text) {
  Node *root = calloc(1, sizeof(Node)); root->needs_layout = 1; root->kind = K_COLUMN; root->arg = mui_dup("", 0);
  Node *stack[64]; int depth[64]; int sp = 0;
  stack[0] = root; depth[0] = -1; sp = 1;
  const char *p = text;
  while (*p) {
    const char *eol = strchr(p, '\n'); size_t len = eol ? (size_t)(eol - p) : strlen(p);
    const char *line = p; p = eol ? eol + 1 : p + len;
    if (len && line[len - 1] == '\r') len--;
    size_t sp_n = 0; while (sp_n < len && line[sp_n] == ' ') sp_n++;
    if (sp_n == len) continue;
    int indent = (int)(sp_n / 2);
    const char *body = line + sp_n; size_t blen = len - sp_n;
    const char *sep = memchr(body, ' ', blen);
    size_t klen = sep ? (size_t)(sep - body) : blen;
    Node *n = calloc(1, sizeof(Node)); n->needs_layout = 1; n->changed = 1;
    n->kind = kind_of(body, klen);
    const char *arg = sep ? sep + 1 : body + blen; size_t alen = blen - (sep ? klen + 1 : klen);
    // Подія (або стиль тексту) — після останнього " @". Для текстів " @" вважається подією лише тоді,
    // коли хвіст схожий на стиль "розмір,вага,#колір" (щоб не ламати звичайний текст зі знаком @).
    const char *at = NULL;
    for (size_t i = 0; i + 1 < alen; i++) if (arg[i] == ' ' && arg[i + 1] == '@') at = arg + i;
    int takes_event = n->kind == K_BUTTON || n->kind == K_SCREEN || n->kind == K_SWITCH || n->kind == K_CHECK ||
                      n->kind == K_FIELD || n->kind == K_TABS || n->kind == K_TEXT || n->kind == K_BIGTEXT;
    if (at && (n->kind == K_TEXT || n->kind == K_BIGTEXT)) {
      int commas = 0, ok = 1;
      for (const char *q = at + 2; q < arg + alen; q++) { if (*q == ',') commas++; else if (!strchr("0123456789.#abcdefABCDEF", *q)) ok = 0; }
      if (commas != 2 || !ok) takes_event = 0;
    }
    if (takes_event && at) { n->arg = mui_dup(arg, (size_t)(at - arg)); n->event = mui_dup(at + 2, alen - (size_t)(at - arg) - 2); }
    else { n->arg = mui_dup(arg, alen); n->event = mui_dup("", 0); }
    text_separators(n); button_color(n);
    while (sp > 1 && depth[sp - 1] >= indent) sp--;
    add_child(stack[sp - 1], n);
    if (sp < 64) { stack[sp] = n; depth[sp] = indent; sp++; }
  }
  return root;
}

// ---------- Перехід: знімок старого вмісту ----------
// Глибока копія піддерева разом з уже порахованою розкладкою (x, y, w, h). Знімок не проходить layout:
// він лише малюється на місці, поки анімується вихід старого вмісту.
static Node *node_clone(const Node *s) {
  Node *c = malloc(sizeof(Node)); *c = *s;
  c->arg = mui_dup(s->arg ? s->arg : "", s->arg ? strlen(s->arg) : 0);
  c->event = mui_dup(s->event ? s->event : "", s->event ? strlen(s->event) : 0);
  c->hintbuf = NULL; c->evbuf = NULL; c->ghost = NULL; c->wbuf = NULL; c->loff = NULL;
  if (s->wbuf) { size_t l = strlen(s->arg); c->wbuf = malloc(l + 1); memcpy(c->wbuf, s->wbuf, l + 1); }
  if (s->loff) { c->loff = malloc(sizeof(int) * (s->nlines + 1)); memcpy(c->loff, s->loff, sizeof(int) * s->nlines); }
  c->ch = s->nch ? malloc(sizeof(Node *) * s->nch) : NULL;
  for (int i = 0; i < s->nch; i++) c->ch[i] = node_clone(s->ch[i]);
  return c;
}
// Новий вміст починає «з чистого аркуша»: прокрутка вгорі, перемикачі без анімації з попереднього екрана.
static void reset_state(Node *n) {
  n->scroll_y = 0; n->ainit = 0;
  for (int i = 0; i < n->nch; i++) reset_state(n->ch[i]);
}
// arg переходу: "вид\x1fтривалість_мс\x1fключ"
static const char *tr_key(const char *a) {
  const char *u = strchr(a, '\x1f'); if (!u) return "";
  u = strchr(u + 1, '\x1f'); return u ? u + 1 : "";
}
static float tr_duration(const char *a) {
  const char *u = strchr(a, '\x1f'); return u ? (float)atof(u + 1) : 300.f;
}
static int tr_is_none(const char *a) {
  const char *u = strchr(a, '\x1f'); size_t l = u ? (size_t)(u - a) : strlen(a);
  return l == strlen("без") && !memcmp(a, "без", l);
}

// ---------- reconcile : перевикористовуємо вузли того ж виду ----------
static void dirty_removed(MuiEngine *e, Node *n) {
  if (n->painted) dirty_add(e, n->ax, n->ay, n->aw, n->ah);
  for (int i = 0; i < n->nch; i++) dirty_removed(e, n->ch[i]);
}

static int reconcile(MuiEngine *e, Node *old, Node *neu) {
  int changed = 0, self = 0;
  if (old->kind != neu->kind || strcmp(old->arg, neu->arg) || strcmp(old->event ? old->event : "", neu->event ? neu->event : "") || old->bg != neu->bg)
    self = 1;
  int in_tr = old->kind == K_TRANSITION && neu->kind == K_TRANSITION;
  if (in_tr) {                                              // змінився ключ -> старий вміст виїжджає, новий заїжджає
    int key_changed = strcmp(tr_key(old->arg), tr_key(neu->arg)) != 0;
    if (key_changed && old->nch > 0) {
      float dur = tr_duration(neu->arg);
      if (dur > 0 && !tr_is_none(neu->arg) && old->ch[0]->painted) {
        node_free(old->ghost); old->ghost = node_clone(old->ch[0]);
        old->trans = 1.f; old->tdur = dur; self = 1;
      }
      reset_state(old->ch[0]);
    }
    e->trans_depth++;
  }
  if (old->kind == K_SCREEN && neu->kind == K_SCREEN && !e->trans_depth) {     // push/pop: змінився стан "є стрілка назад"
    int ob = old->event && *old->event, nb = neu->event && *neu->event;
    if (ob != nb) { old->trans = 1.f; old->dir = nb ? 1 : -1; }
  }
  free(old->arg); old->arg = neu->arg; neu->arg = NULL;
  free(old->event); old->event = neu->event; neu->event = NULL;
  old->kind = neu->kind; old->bg = neu->bg;
  int sub = 0;
  int common = old->nch < neu->nch ? old->nch : neu->nch;
  for (int i = 0; i < common; i++) {
    if (old->ch[i]->kind == neu->ch[i]->kind) { sub += reconcile(e, old->ch[i], neu->ch[i]); node_free(neu->ch[i]); neu->ch[i] = NULL; }
    else { dirty_removed(e, old->ch[i]); node_free(old->ch[i]); old->ch[i] = neu->ch[i]; neu->ch[i] = NULL; sub++; }
  }
  for (int i = common; i < neu->nch; i++) { add_child(old, neu->ch[i]); neu->ch[i] = NULL; sub++; }
  for (int i = neu->nch; i < old->nch; i++) { dirty_removed(e, old->ch[i]); node_free(old->ch[i]); sub++; }
  if (neu->nch < old->nch) old->nch = neu->nch;
  if (in_tr) e->trans_depth--;
  if (self) old->changed = 1;
  if (self || sub) old->needs_layout = 1;   // змінився сам вузол або структура під ним
  changed = self + sub;
  return changed;
}

static int apply_root(MuiEngine *e, Node *neu) {
  int changed;
  if (!e->root) { e->root = neu; return 1 + neu->nch; }
  changed = reconcile(e, e->root, neu);
  node_free(neu);
  return changed;
}

int mui_set_tree(MuiEngine *e, const char *tree_text) { return apply_root(e, parse(tree_text)); }

// ---------- API для скомпільованих застосунків: вузли будуються напряму, без тексту ----------
MuiNode *mui_node_new(const char *kind, const char *arg, const char *event) {
  Node *n = calloc(1, sizeof(Node)); n->needs_layout = 1; n->changed = 1;
  n->kind = kind_of(kind, strlen(kind));
  n->arg = mui_dup(arg ? arg : "", arg ? strlen(arg) : 0);
  n->event = mui_dup(event ? event : "", event ? strlen(event) : 0);
  button_color(n);
  return n;
}
void mui_node_add(MuiNode *parent, MuiNode *child) { add_child(parent, child); }
int mui_set_root(MuiEngine *e, MuiNode *screen) {
  Node *root = calloc(1, sizeof(Node)); root->needs_layout = 1; root->kind = K_COLUMN; root->arg = mui_dup("", 0);
  add_child(root, screen);
  return apply_root(e, root);
}

// ---------- layout (box protocol: обмеження вниз, розмір вгору) ----------
typedef struct { float minw, maxw, minh, maxh; } Cons;
#define INF 1e9f
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

#define APPBAR_H 56.f
#define BTN_PADX 28.f
#define BTN_PADY 12.f
#define BTN_MINH 44.f
#define BTN_GAP 6.f

static void measure_text(MuiEngine *e, const char *t, float size, int bold, float *w, float *h) {
  e->measure(t, size, bold, w, h, e->user);
}

// Стиль тексту зберігається в event: "розмір,вага,#RRGGBB" (порожні частини — типові значення)
static void text_style(const Node *n, float *size, int *bold, uint32_t *color, const Pal *pal) {
  *size = n->kind == K_BIGTEXT ? 64.f : 16.f; *bold = n->kind == K_BIGTEXT; *color = pal ? pal->text : 0;
  const char *a = n->event; if (!a || !*a) return;
  const char *c1 = strchr(a, ','); float sz = (float)atof(a); if (sz > 0) *size = sz;
  if (!c1) return;
  if (c1[1] == '1') *bold = 1; else if (c1[1] == '0') *bold = 0;
  const char *c2 = strchr(c1 + 1, ',');
  if (c2 && c2[1] == '#' && pal) *color = 0xFF000000u | (uint32_t)strtoul(c2 + 2, NULL, 16);
}

static void layout(MuiEngine *e, Node *n, Cons c);
// ---------- Flex (Row/Column) з вирівнюванням і проміжками ----------
enum { A_START, A_CENTER, A_END, A_BETWEEN, A_AROUND, A_STRETCH };
static int align_word(const char *w, size_t len) {
  static const struct { const char *k; int v; } t[] = {{"початок", A_START}, {"центр", A_CENTER}, {"кінець", A_END},
                                                       {"між", A_BETWEEN}, {"навколо", A_AROUND}, {"розтягнути", A_STRETCH}};
  for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (strlen(t[i].k) == len && !memcmp(t[i].k, w, len)) return t[i].v;
  return -1;
}
// arg: "головна,поперечна,проміжок"; порожні частини — типові значення
static void flex_params(const char *a, int *mainA, int *crossA, float *gap) {
  *mainA = A_START; *crossA = A_CENTER; *gap = 0;
  for (int part = 0; part < 3 && a; part++) {
    const char *end = strchr(a, ','); size_t len = end ? (size_t)(end - a) : strlen(a);
    while (len && *a == ' ') { a++; len--; }
    while (len && a[len - 1] == ' ') len--;
    if (len) {
      if (part == 2) *gap = (float)atof(a);
      else { int v = align_word(a, len); if (v >= 0) { if (part == 0) *mainA = v; else *crossA = v; } }
    }
    a = end ? end + 1 : NULL;
  }
}

static void layout_flex(MuiEngine *e, Node *n, Cons c, int vertical) {
  int mainA, crossA; float gap; flex_params(n->arg, &mainA, &crossA, &gap);
  float maxMain = vertical ? c.maxh : c.maxw, maxCross = vertical ? c.maxw : c.maxh;
  float cmin = (crossA == A_STRETCH && maxCross < INF) ? maxCross : 0;
  float total = 0; int nexp = 0, cnt = n->nch;
  #define CONS(mn, mx) (vertical ? (Cons){cmin, maxCross, mn, mx} : (Cons){mn, mx, cmin, maxCross})
  for (int i = 0; i < cnt; i++) {
    Node *ch = n->ch[i];
    if (ch->kind == K_EXPANDED) { nexp++; continue; }
    layout(e, ch, CONS(0, INF)); total += vertical ? ch->h : ch->w;
  }
  total += gap * (cnt > 1 ? cnt - 1 : 0);
  int fill = nexp && maxMain < INF;
  float each = fill ? clampf((maxMain - total) / nexp, 0, INF) : 0;
  for (int i = 0; i < cnt; i++) {
    Node *ch = n->ch[i];
    if (ch->kind != K_EXPANDED) continue;
    layout(e, ch, fill ? CONS(each, each) : CONS(0, INF));
    total += vertical ? ch->h : ch->w;
  }
  float crossSize = 0;
  for (int i = 0; i < cnt; i++) { float cs = vertical ? n->ch[i]->w : n->ch[i]->h; if (cs > crossSize) crossSize = cs; }
  if (maxCross < INF && (vertical || crossA == A_STRETCH)) crossSize = maxCross;
  float mainSize = total;
  if (maxMain < INF && (fill || mainA != A_START)) mainSize = maxMain;
  float free_ = mainSize - total; if (free_ < 0) free_ = 0;
  float pos = 0, extra = 0;
  switch (mainA) {
    case A_CENTER: pos = free_ / 2; break;
    case A_END: pos = free_; break;
    case A_BETWEEN: if (cnt > 1) extra = free_ / (cnt - 1); break;
    case A_AROUND: if (cnt > 0) { extra = free_ / cnt; pos = extra / 2; } break;
    default: break;
  }
  for (int i = 0; i < cnt; i++) {
    Node *ch = n->ch[i];
    float cm = vertical ? ch->h : ch->w, cc = vertical ? ch->w : ch->h, co = 0;
    if (crossA == A_CENTER) co = (crossSize - cc) / 2; else if (crossA == A_END) co = crossSize - cc;
    if (vertical) { ch->y = pos; ch->x = co; } else { ch->x = pos; ch->y = co; }
    pos += cm + gap + extra;
  }
  n->w = vertical ? crossSize : mainSize; n->h = vertical ? mainSize : crossSize;
  #undef CONS
}


// Перемикач/прапорець: arg = "підпис\x1f0|1". Повертає підпис (NUL-термінований, у hintbuf) і стан.
static const char *toggle_label(Node *n, int *on) {
  const char *us = strchr(n->arg, '\x1f'); size_t l = us ? (size_t)(us - n->arg) : strlen(n->arg);
  *on = us && us[1] == '1';
  n->hintbuf = realloc(n->hintbuf, l + 1); memcpy(n->hintbuf, n->arg, l); n->hintbuf[l] = 0;
  return n->hintbuf;
}

static void layout(MuiEngine *e, Node *n, Cons c) {
  if (!n->needs_layout && n->cminw == c.minw && n->cmaxw == c.maxw && n->cminh == c.minh && n->cmaxh == c.maxh) return;
  n->cminw = c.minw; n->cmaxw = c.maxw; n->cminh = c.minh; n->cmaxh = c.maxh;
  n->needs_layout = 0; e->laid_out++;
  switch (n->kind) {
  case K_SCREEN: {
    n->w = c.maxw < INF ? c.maxw : 0; n->h = c.maxh < INF ? c.maxh : 0;
    for (int i = 0; i < n->nch; i++) {
      Cons cc = {0, n->w, 0, n->h - APPBAR_H};
      layout(e, n->ch[i], cc); n->ch[i]->x = 0; n->ch[i]->y = APPBAR_H;
    }
    break;
  }
  case K_COLUMN: layout_flex(e, n, c, 1); break;
  case K_ROW: layout_flex(e, n, c, 0); break;
  case K_SCROLL: {
    float y = 0;
    for (int i = 0; i < n->nch; i++) {
      Cons cc = {0, c.maxw, 0, INF};
      layout(e, n->ch[i], cc); n->ch[i]->y = y; y += n->ch[i]->h;
    }
    n->w = c.maxw < INF ? c.maxw : 0;
    n->content_h = y;
    n->h = c.maxh < INF ? c.maxh : y;
    for (int i = 0; i < n->nch; i++) n->ch[i]->x = (n->w - n->ch[i]->w) / 2;
    float mx = n->content_h - n->h; if (mx < 0) mx = 0;
    n->scroll_y = clampf(n->scroll_y, 0, mx);
    break;
  }
  case K_EXPANDED: {
    float w = 0, h = 0;
    for (int i = 0; i < n->nch; i++) {
      layout(e, n->ch[i], c); n->ch[i]->x = 0; n->ch[i]->y = 0;
      if (n->ch[i]->w > w) w = n->ch[i]->w;
      if (n->ch[i]->h > h) h = n->ch[i]->h;
    }
    n->w = (c.minw == c.maxw && c.maxw < INF) || c.maxw < INF ? c.maxw : w;
    n->h = (c.minh == c.maxh && c.maxh < INF) ? c.maxh : h;
    break;
  }
  case K_TABS: {   // arg = "а|б|в\x1fіндекс_активної"; подія = база + індекс
    free(n->wbuf); free(n->loff);
    size_t len = strlen(n->arg); n->wbuf = mui_dup(n->arg, len); n->loff = malloc(sizeof(int) * (len + 2));
    n->nlines = 0; n->active = 0; n->loff[n->nlines++] = 0;
    for (size_t i = 0; i < len; i++) {
      if (n->wbuf[i] == '|') { n->wbuf[i] = 0; n->loff[n->nlines++] = (int)i + 1; }
      else if (n->wbuf[i] == '\x1f') { n->wbuf[i] = 0; n->active = atoi(n->wbuf + i + 1); }
    }
    n->w = c.maxw < INF ? c.maxw : 300; n->h = 56;
    break;
  }
  case K_TRANSITION:   // як Тема: обгортка над вмістом; анімацію малює paint
  case K_THEME: {   // обгортка: діти на весь простір, палітра обирається під час малювання
    float w = 0, h = 0;
    for (int i = 0; i < n->nch; i++) { layout(e, n->ch[i], c); n->ch[i]->x = 0; n->ch[i]->y = 0; if (n->ch[i]->w > w) w = n->ch[i]->w; if (n->ch[i]->h > h) h = n->ch[i]->h; }
    n->w = w; n->h = h; break;
  }
  case K_DIVIDER: n->w = c.maxw < INF ? c.maxw : 0; n->h = 17; break;
  case K_PROGRESS: n->w = c.maxw < INF ? c.maxw : 232; n->h = 24; break;
  case K_BADGE: {
    float tw, th; measure_text(e, n->arg, 13.f, 1, &tw, &th);
    n->w = tw + 20; n->h = th + 10 + 2 * 4; break;
  }
  case K_SWITCH: case K_CHECK: {
    int on; const char *lb = toggle_label(n, &on); float tw, th; measure_text(e, lb, 16.f, 0, &tw, &th);
    n->w = c.maxw < INF ? c.maxw : tw + 32 + 56; n->h = 48; break;
  }
  case K_FIELD: {   // текстове поле: висота 48, ширина на всю доступну (мінус поля 16)
    n->w = c.maxw < INF ? clampf(c.maxw - 32, 0, INF) + 32 : 240;
    n->h = 48 + 2 * BTN_GAP;
    break;
  }
  case K_STACK: {   // діти одне на одному (останній — зверху), по центру
    float w = 0, h = 0;
    for (int i = 0; i < n->nch; i++) {
      Cons cc = {0, c.maxw, 0, c.maxh};
      layout(e, n->ch[i], cc);
      if (n->ch[i]->w > w) w = n->ch[i]->w;
      if (n->ch[i]->h > h) h = n->ch[i]->h;
    }
    if (c.maxw < INF && c.minw == c.maxw) w = c.maxw;
    n->w = w; n->h = h;
    for (int i = 0; i < n->nch; i++) { n->ch[i]->x = (w - n->ch[i]->w) / 2; n->ch[i]->y = (h - n->ch[i]->h) / 2; }
    break;
  }
  case K_CARD: {    // картка: фон із заокругленням + відступ 12
    float p = 12, w = 0, h = 0;
    for (int i = 0; i < n->nch; i++) {
      Cons cc = {0, c.maxw < INF ? clampf(c.maxw - 2 * p, 0, INF) : INF, 0, INF};
      layout(e, n->ch[i], cc); n->ch[i]->x = p; n->ch[i]->y = p;
      if (n->ch[i]->w > w) w = n->ch[i]->w;
      if (n->ch[i]->h > h) h = n->ch[i]->h;
    }
    n->w = clampf(w + 2 * p, c.minw, c.maxw); n->h = clampf(h + 2 * p, c.minh, c.maxh);
    break;
  }
  case K_PADDING: {
    float p = (float)atof(n->arg), w = 0, h = 0;
    for (int i = 0; i < n->nch; i++) {
      Cons cc = {0, c.maxw < INF ? clampf(c.maxw - 2 * p, 0, INF) : INF, 0, c.maxh < INF ? clampf(c.maxh - 2 * p, 0, INF) : INF};
      layout(e, n->ch[i], cc); n->ch[i]->x = p; n->ch[i]->y = p;
      if (n->ch[i]->w > w) w = n->ch[i]->w;
      if (n->ch[i]->h > h) h = n->ch[i]->h;
    }
    n->w = w + 2 * p; n->h = h + 2 * p;
    break;
  }
  case K_SPACER: {
    float px = (float)atof(n->arg);
    n->w = clampf(px, c.minw, c.maxw); n->h = clampf(px, c.minh, c.maxh);
    break;
  }
  case K_TEXT: case K_BIGTEXT: {
    float size; int bold; uint32_t tc; text_style(n, &size, &bold, &tc, NULL);
    float w, h; measure_text(e, n->arg, size, bold, &w, &h);
    free(n->wbuf); free(n->loff); n->wbuf = NULL; n->loff = NULL; n->nlines = 1; n->line_h = h;
    if (c.maxw < INF && w > c.maxw && strchr(n->arg, ' ')) {      // жадібний перенос за словами
      size_t len = strlen(n->arg);
      n->wbuf = mui_dup(n->arg, len); n->loff = malloc(sizeof(int) * (len + 1));
      n->nlines = 0; n->loff[n->nlines++] = 0;
      size_t line_start = 0, last_space = (size_t)-1; float maxlw = 0;
      for (size_t i = 0; i <= len; i++) {
        if (i < len && n->wbuf[i] != ' ') continue;
        // слово закінчується в i; перевіряємо, чи рядок [line_start, i) ще влазить
        char saved = n->wbuf[i]; n->wbuf[i] = 0;
        float lw, lh; measure_text(e, n->wbuf + line_start, size, bold, &lw, &lh);
        n->wbuf[i] = saved;
        if (lw > c.maxw && last_space != (size_t)-1) {            // не влазить: розриваємо на попередньому пробілі
          n->wbuf[last_space] = 0; n->loff[n->nlines++] = (int)last_space + 1;
          line_start = last_space + 1; last_space = (size_t)-1; i = line_start - 1; continue;
        }
        if (lw > maxlw) maxlw = lw;
        last_space = i;
      }
      // ширина = найдовший рядок (виміряємо остаточно)
      maxlw = 0;
      for (int k = 0; k < n->nlines; k++) { float lw, lh; measure_text(e, n->wbuf + n->loff[k], size, bold, &lw, &lh); if (lw > maxlw) maxlw = lw; }
      w = maxlw;
    }
    n->w = clampf(w, c.minw, c.maxw); n->h = clampf(n->nlines * n->line_h, c.minh, c.maxh);
    break;
  }
  case K_BUTTON: {
    float w, h; measure_text(e, n->arg, 16.f, 0, &w, &h);
    n->w = clampf(w + 2 * BTN_PADX, c.minw, c.maxw);
    float inner = clampf(h + 2 * BTN_PADY, BTN_MINH, c.maxh);
    if (c.minh > inner + 2 * BTN_GAP) inner = c.minh - 2 * BTN_GAP;     // жорстка висота (розтягнути): кнопка заповнює її
    n->h = inner + BTN_GAP * 2;  // зовнішній відступ
    break;
  }
  default: n->w = 0; n->h = 0;
  }
}

// ---------- paint -> display list ----------
static void push(MuiEngine *e, MuiCmd c) {
  if (e->alpha < 1.f && (c.type == MUI_RECT || c.type == MUI_TEXT)) {
    uint32_t a = (uint32_t)((float)(c.color >> 24) * e->alpha + 0.5f);
    c.color = (c.color & 0x00FFFFFFu) | (a << 24);
  }
  if (e->ncmds == e->cap) { e->cap = e->cap ? e->cap * 2 : 64; e->cmds = realloc(e->cmds, e->cap * sizeof(MuiCmd)); }
  e->cmds[e->ncmds++] = c;
}

static float screen_offset(const Node *n) {   // кубічне пом'якшення: залишок^3 * ширина
  if (n->kind != K_SCREEN || n->trans <= 0) return 0;
  return n->dir * n->trans * n->trans * n->trans * n->w;
}
static float tgt_of(const Node *n) {           // цільове значення анімованої величини
  if (n->kind == K_PROGRESS) { float v = (float)atof(n->arg); return v < 0 ? 0 : v > 1 ? 1 : v; }
  const char *us = strchr(n->arg, '\x1f'); return us && us[1] == '1' ? 1.f : 0.f;
}
static uint32_t lerp_col(uint32_t a, uint32_t b, float t) {
  uint32_t r = 0;
  for (int sh = 0; sh <= 24; sh += 8) {
    float ca = (float)((a >> sh) & 0xFF), cb = (float)((b >> sh) & 0xFF);
    r |= ((uint32_t)(ca + (cb - ca) * t + 0.5f) & 0xFF) << sh;
  }
  return r;
}

// Види переходів. Частки — від ширини/висоти вікна; «нове» заїжджає з зсуву (nx, ny, nypx) і прозорості na0,
// «старе» (знімок) відїжджає на (gx, gy). top = 1: знімок малюється над новим (виїжджає назад, як pop).
typedef struct { const char *name; float nx, ny, nypx, na0, gx, gy; int top; } TrKind;
static const TrKind TR_KINDS[] = {
  {"згасання",       0,     0, 0,  0, 0,     0, 0},
  {"зсув",           1,     0, 0,  1, -0.3f, 0, 0},   // push: нове справа, старе трохи вліво
  {"зсув_назад",    -0.3f,  0, 0,  1, 1,     0, 1},   // pop: старе виїжджає вправо, нове під ним
  {"карусель",       1,     0, 0,  1, -1,    0, 0},   // обидва їдуть разом: нове справа
  {"карусель_назад",-1,     0, 0,  1, 1,     0, 0},
  {"знизу",          0,     1, 0,  1, 0,     0, 0},   // модальне вікно знизу
  {"знизу_назад",    0,     0, 0,  1, 0,     1, 1},
  {"підйом",         0,     0, 24, 0, 0,     0, 0},   // згасання + легкий підйом
};
static const TrKind *tr_kind(const char *a) {
  const char *u = strchr(a, '\x1f'); size_t l = u ? (size_t)(u - a) : strlen(a);
  for (size_t i = 0; i < sizeof TR_KINDS / sizeof *TR_KINDS; i++)
    if (strlen(TR_KINDS[i].name) == l && !memcmp(TR_KINDS[i].name, a, l)) return &TR_KINDS[i];
  return &TR_KINDS[0];
}

static void paint(MuiEngine *e, Node *n, float ox, float oy);

static void paint_transition(MuiEngine *e, Node *n, float x, float y) {
  if (n->trans <= 0 || !n->ghost) { for (int i = 0; i < n->nch; i++) paint(e, n->ch[i], x, y); return; }
  const TrKind *t = tr_kind(n->arg);
  float k = n->trans * n->trans * n->trans, ease = 1.f - k;   // кубічне пом'якшення (як у переході екрана)
  const Pal *pal = e->pal; float a0 = e->alpha;
  MuiCmd cl = {MUI_CLIP, x, y, n->w, n->h, 0, 0, NULL, 0, 0}; push(e, cl);
  for (int pass = 0; pass < 2; pass++) {
    int ghost_now = (pass == 0) != (t->top != 0);             // top: знімок другим (над новим)
    if (ghost_now) {
      paint(e, n->ghost, x + t->gx * n->w * ease, y + t->gy * n->h * ease);
      e->pal = pal;
    } else {
      e->alpha = a0 * (t->na0 + (1.f - t->na0) * ease);
      for (int i = 0; i < n->nch; i++) paint(e, n->ch[i], x + t->nx * n->w * k, y + t->ny * n->h * k + t->nypx * k);
      e->alpha = a0;
    }
  }
  MuiCmd ce = {MUI_CLIP_END, 0, 0, 0, 0, 0, 0, NULL, 0, 0}; push(e, ce);
}

static void paint(MuiEngine *e, Node *n, float ox, float oy) {
  float x = ox + n->x, y = oy + n->y;
  if ((n->kind == K_SWITCH || n->kind == K_PROGRESS) && !n->ainit) { n->disp = tgt_of(n); n->ainit = 1; }
  if (n->kind == K_SCREEN && n->trans > 0) {
    MuiCmd bd = {MUI_RECT, x, y, n->w, n->h, e->pal->divider, 0, NULL, 0, 0}; push(e, bd);   // підкладка під екраном, що заїжджає
    x += screen_offset(n);
  }
  if (!n->painted || n->changed || n->ax != x || n->ay != y || n->aw != n->w || n->ah != n->h) {
    if (n->painted) dirty_add(e, n->ax, n->ay, n->aw, n->ah);
    dirty_add(e, x, y, n->w, n->h);
  }
  n->ax = x; n->ay = y; n->aw = n->w; n->ah = n->h; n->painted = 1; n->changed = 0;
  switch (n->kind) {
  case K_SCREEN: {
    MuiCmd bgr = {MUI_RECT, x, y, n->w, n->h, e->pal->bg, 0, NULL, 0, 0}; push(e, bgr);
    MuiCmd bar = {MUI_RECT, x, y, n->w, APPBAR_H, e->pal->appbar, 0, NULL, 0, 0}; push(e, bar);
    float tw, th; measure_text(e, n->arg, 18.f, 1, &tw, &th);
    int back = n->event && *n->event;      // є подія "назад" -> стрілка в AppBar
    if (back) {
      float aw, ah; measure_text(e, "‹", 32.f, 1, &aw, &ah);
      MuiCmd ar = {MUI_TEXT, x + 18, y + (APPBAR_H - ah) / 2 - 2, aw, ah, 0xFFFFFFFF, 0, "‹", 32.f, 1}; push(e, ar);
    }
    MuiCmd t = {MUI_TEXT, x + (back ? 52 : 16), y + (APPBAR_H - th) / 2, tw, th, e->pal->title, 0, n->arg, 18.f, 1}; push(e, t);
    break;
  }
  case K_TEXT: case K_BIGTEXT: {
    float size; int bold; uint32_t tc; text_style(n, &size, &bold, &tc, e->pal);
    if (n->nlines > 1 && n->wbuf) {
      for (int k = 0; k < n->nlines; k++) {
        MuiCmd t = {MUI_TEXT, x, y + k * n->line_h, n->w, n->line_h, tc, 0, n->wbuf + n->loff[k], size, bold}; push(e, t);
      }
    } else {
      MuiCmd t = {MUI_TEXT, x, y, n->w, n->h, tc, 0, n->arg, size, bold}; push(e, t);
    }
    break;
  }
  case K_TABS: {
    MuiCmd bg = {MUI_RECT, x, y, n->w, n->h, e->pal->tabbar, 0, NULL, 0, 0}; push(e, bg);
    MuiCmd ln = {MUI_RECT, x, y, n->w, 1, e->pal->divider, 0, NULL, 0, 0}; push(e, ln);
    float cw = n->nlines ? n->w / n->nlines : n->w;
    for (int k = 0; k < n->nlines; k++) {
      int on = k == n->active; const char *lb = n->wbuf + n->loff[k]; float tw, th;
      measure_text(e, lb, 14.f, on, &tw, &th);
      if (on) { MuiCmd ind = {MUI_RECT, x + k * cw + (cw - 28) / 2, y + 1, 28, 3, e->pal->primary, 1.5f, NULL, 0, 0}; push(e, ind); }
      MuiCmd t = {MUI_TEXT, x + k * cw + (cw - tw) / 2, y + (n->h - th) / 2 + 2, tw, th, on ? e->pal->primary : e->pal->tab_off, 0, lb, 14.f, on}; push(e, t);
    }
    break;
  }
  case K_THEME: e->pal = !strcmp(n->arg, "темна") ? &PAL_DARK : &PAL_LIGHT; break;
  case K_DIVIDER: {
    MuiCmd r = {MUI_RECT, x + 16, y + 8, n->w - 32, 1, e->pal->divider, 0, NULL, 0, 0}; push(e, r);
    break;
  }
  case K_PROGRESS: {
    float v = n->disp; v = v < 0 ? 0 : v > 1 ? 1 : v;
    float tw = n->w - 32;
    MuiCmd t = {MUI_RECT, x + 16, y + 8, tw, 8, e->pal->track, 4, NULL, 0, 0}; push(e, t);
    if (v > 0) { float fw = tw * v < 8 ? 8 : tw * v; MuiCmd f = {MUI_RECT, x + 16, y + 8, fw, 8, e->pal->primary, 4, NULL, 0, 0}; push(e, f); }
    break;
  }
  case K_BADGE: {
    MuiCmd b = {MUI_RECT, x, y + 4, n->w, n->h - 8, e->pal->badge, (n->h - 8) / 2, NULL, 0, 0}; push(e, b);
    float tw, th; measure_text(e, n->arg, 13.f, 1, &tw, &th);
    MuiCmd t = {MUI_TEXT, x + 10, y + 4 + 5, tw, th, e->pal->badge_text, 0, n->arg, 13.f, 1}; push(e, t);
    break;
  }
  case K_SWITCH: {
    int on; const char *lb = toggle_label(n, &on); float tw, th; measure_text(e, lb, 16.f, 0, &tw, &th);
    MuiCmd t = {MUI_TEXT, x + 16, y + (n->h - th) / 2, tw, th, e->pal->text, 0, lb, 16.f, 0}; push(e, t);
    float tx = x + n->w - 16 - 46, ty = y + (n->h - 26) / 2;
    MuiCmd tr = {MUI_RECT, tx, ty, 46, 26, lerp_col(e->pal->track_off, e->pal->primary, n->disp), 13, NULL, 0, 0}; push(e, tr);
    MuiCmd kn = {MUI_RECT, tx + 2 + 20 * n->disp, ty + 2, 22, 22, 0xFFFFFFFF, 11, NULL, 0, 0}; push(e, kn);
    break;
  }
  case K_CHECK: {
    int on; const char *lb = toggle_label(n, &on); float tw, th; measure_text(e, lb, 16.f, 0, &tw, &th);
    float by = y + (n->h - 24) / 2;
    MuiCmd bo = {MUI_RECT, x + 16, by, 24, 24, on ? e->pal->primary : e->pal->field_border, 6, NULL, 0, 0}; push(e, bo);
    if (!on) { MuiCmd in = {MUI_RECT, x + 18, by + 2, 20, 20, e->pal->field_bg, 4, NULL, 0, 0}; push(e, in); }
    else { MuiCmd ck = {MUI_TEXT, x + 16 + 5, by + 2, 14, 20, 0xFFFFFFFF, 0, "✓", 16.f, 1}; push(e, ck); }
    MuiCmd t = {MUI_TEXT, x + 16 + 24 + 12, y + (n->h - th) / 2, tw, th, e->pal->text, 0, lb, 16.f, 0}; push(e, t);
    break;
  }
  case K_FIELD: {
    const char *us = strchr(n->arg, '\x1f');
    const char *hint = n->arg; size_t hl = us ? (size_t)(us - n->arg) : strlen(n->arg);
    const char *val = us ? us + 1 : "";
    float fx = x + 16, fw = n->w - 32, fh = n->h - 2 * BTN_GAP, fy = y + BTN_GAP;
    MuiCmd o = {MUI_RECT, fx, fy, fw, fh, e->pal->field_border, 10, NULL, 0, 0}; push(e, o);
    MuiCmd in = {MUI_RECT, fx + 1, fy + 1, fw - 2, fh - 2, e->pal->field_bg, 9, NULL, 0, 0}; push(e, in);
    const char *shown = *val ? val : hint; uint32_t col = *val ? e->pal->text : e->pal->hint;
    if (*val || hl) {
      if (!*val) { n->hintbuf = realloc(n->hintbuf, hl + 1); memcpy(n->hintbuf, hint, hl); n->hintbuf[hl] = 0; shown = n->hintbuf; }
      float tw, th; measure_text(e, shown, 16.f, 0, &tw, &th);
      MuiCmd t = {MUI_TEXT, fx + 12, fy + (fh - th) / 2, tw, th, col, 0, shown, 16.f, 0}; push(e, t);
    }
    break;
  }
  case K_CARD: {
    MuiCmd r = {MUI_RECT, x, y, n->w, n->h, e->pal->surface, 12, NULL, 0, 0}; push(e, r);
    break;
  }
  case K_BUTTON: {
    float bh = n->h - 2 * BTN_GAP;
    MuiCmd r = {MUI_RECT, x, y + BTN_GAP, n->w, bh, n->bg ? n->bg : e->pal->primary, 12, NULL, 0, 0}; push(e, r);
    float tw, th; measure_text(e, n->arg, 16.f, 0, &tw, &th);
    MuiCmd t = {MUI_TEXT, x + (n->w - tw) / 2, y + BTN_GAP + (bh - th) / 2, tw, th, e->pal->on_primary, 0, n->arg, 16.f, 0}; push(e, t);
    break;
  }
  default: break;
  }
  if (n->kind == K_TRANSITION) { paint_transition(e, n, x, y); return; }
  if (n->kind == K_SCROLL) {
    MuiCmd cl = {MUI_CLIP, x, y, n->w, n->h, 0, 0, NULL, 0, 0}; push(e, cl);
    for (int i = 0; i < n->nch; i++) {
      float cy = y - n->scroll_y + n->ch[i]->y;
      if (cy + n->ch[i]->h < y || cy > y + n->h) continue;   // поза в'юпортом — не малюємо
      paint(e, n->ch[i], x, y - n->scroll_y);
    }
    MuiCmd ce = {MUI_CLIP_END, 0, 0, 0, 0, 0, 0, NULL, 0, 0}; push(e, ce);
    return;
  }
  for (int i = 0; i < n->nch; i++) paint(e, n->ch[i], x, y);
}

void mui_layout(MuiEngine *e, float width, float height) {
  if (width != e->width || height != e->height) { dirty_add(e, 0, 0, width, height); }
  e->width = width; e->height = height; e->ncmds = 0; e->laid_out = 0; e->pal = &PAL_LIGHT; e->alpha = 1.f;
  if (!e->root) return;
  Cons c = {width, width, height, height};
  for (int i = 0; i < e->root->nch; i++) { layout(e, e->root->ch[i], c); e->root->ch[i]->x = e->root->ch[i]->y = 0; paint(e, e->root->ch[i], 0, 0); }
}

int mui_take_dirty_rect(MuiEngine *e, float *x, float *y, float *w, float *h) {
  if (!e->has_dirty) return 0;
  *x = e->dx0; *y = e->dy0; *w = e->dx1 - e->dx0; *h = e->dy1 - e->dy0;
  e->has_dirty = 0; return 1;
}
int mui_stats_laid_out(MuiEngine *e) { return e->laid_out; }

const MuiCmd *mui_display_list(MuiEngine *e, size_t *count) { *count = e->ncmds; return e->cmds; }

// ---------- hit-test ----------
static const char *hit_value;
static const char *hit(Node *n, float ox, float oy, float px, float py, int field) {
  float x = ox + n->x + screen_offset(n), y = oy + n->y, cy = y;
  if (n->kind == K_TRANSITION && n->trans > 0) return NULL;   // поки вікна міняються, тапи ігноруються
  if (n->kind == K_SCROLL) {
    if (px < x || px > x + n->w || py < y || py > y + n->h) return NULL;
    cy = y - n->scroll_y;
  }
  for (int i = n->nch - 1; i >= 0; i--) { const char *r = hit(n->ch[i], x, cy, px, py, field); if (r) return r; }
  if (!field && n->kind == K_SCREEN && n->event && *n->event) {     // стрілка "назад"
    if (px >= x && px <= x + 56 && py >= y && py <= y + APPBAR_H) return n->event;
  }
  if (!field && n->kind == K_TABS && n->event && *n->event && n->nlines) {
    if (px >= x && px <= x + n->w && py >= y && py <= y + n->h) {
      int idx = (int)((px - x) / (n->w / n->nlines)); if (idx >= n->nlines) idx = n->nlines - 1;
      size_t l = strlen(n->event) + 16; n->evbuf = realloc(n->evbuf, l); snprintf(n->evbuf, l, "%s%d", n->event, idx);
      return n->evbuf;
    }
  }
  if (!field && (n->kind == K_SWITCH || n->kind == K_CHECK) && n->event && *n->event) {
    if (px >= x && px <= x + n->w && py >= y && py <= y + n->h) return n->event;
  }
  if (!field && n->kind == K_BUTTON && n->event && *n->event) {
    float by = y + BTN_GAP, bh = n->h - 2 * BTN_GAP;
    if (px >= x && px <= x + n->w && py >= by && py <= by + bh) return n->event;
  }
  if (field && n->kind == K_FIELD && n->event && *n->event) {
    if (px >= x + 16 && px <= x + n->w - 16 && py >= y + BTN_GAP && py <= y + n->h - BTN_GAP) { hit_value = strchr(n->arg, '\x1f'); hit_value = hit_value ? hit_value + 1 : ""; return n->event; }
  }
  return NULL;
}

const char *mui_hit_test(MuiEngine *e, float px, float py) {
  if (!e->root) return NULL;
  for (int i = 0; i < e->root->nch; i++) { const char *r = hit(e->root->ch[i], 0, 0, px, py, 0); if (r) return r; }
  return NULL;
}

const char *mui_hit_field(MuiEngine *e, float px, float py, const char **value) {
  if (!e->root) return NULL;
  for (int i = 0; i < e->root->nch; i++) {
    const char *r = hit(e->root->ch[i], 0, 0, px, py, 1);
    if (r) { if (value) *value = hit_value; return r; }
  }
  return NULL;
}

static Node *find_scroll(Node *n, float ox, float oy, float px, float py, Node *best) {
  float x = ox + n->x, y = oy + n->y, cy = y;
  if (n->kind == K_SCROLL) {
    if (px < x || px > x + n->w || py < y || py > y + n->h) return best;
    best = n; cy = y - n->scroll_y;
  }
  for (int i = 0; i < n->nch; i++) best = find_scroll(n->ch[i], x, cy, px, py, best);
  return best;
}

int mui_scroll(MuiEngine *e, float px, float py, float dy) {
  if (!e->root) return 0;
  Node *sc = NULL;
  for (int i = 0; i < e->root->nch; i++) sc = find_scroll(e->root->ch[i], 0, 0, px, py, sc);
  if (!sc) return 0;
  float mx = sc->content_h - sc->h; if (mx < 0) mx = 0;
  float ns = clampf(sc->scroll_y + dy, 0, mx);
  if (ns == sc->scroll_y) return 0;
  sc->scroll_y = ns;
  return 1;
}

static float absf(float v) { return v < 0 ? -v : v; }

static int tick_node(MuiEngine *e, Node *n, float dt) {
  int act = 0;
  if ((n->kind == K_SWITCH || n->kind == K_PROGRESS) && n->ainit) {
    float t = tgt_of(n), d = t - n->disp;
    if (absf(d) > 0.002f) {
      if (n->kind == K_SWITCH) { float step = dt / 180.f; n->disp += d > 0 ? (d < step ? d : step) : (d > -step ? d : -step); }
      else { float k = dt / 90.f; n->disp += d * (k > 1 ? 1 : k); }
      if (dt > 0 && absf(t - n->disp) <= 0.002f) n->disp = t;
      dirty_add(e, n->ax, n->ay, n->aw, n->ah); act = 1;
    }
  }
  if (n->kind == K_SCREEN && n->trans > 0) {
    n->trans -= dt / 260.f; if (n->trans < 0) n->trans = 0;
    dirty_add(e, n->ax - n->w, n->ay, 3 * n->w, n->ah); act = 1;
  }
  if (n->kind == K_TRANSITION && n->trans > 0) {
    n->trans -= dt / (n->tdur > 0 ? n->tdur : 300.f);
    if (n->trans <= 0) { n->trans = 0; node_free(n->ghost); n->ghost = NULL; }
    dirty_add(e, n->ax - n->w, n->ay - n->h, 3 * n->w, 3 * n->h); act = 1;
  }
  for (int i = 0; i < n->nch; i++) if (tick_node(e, n->ch[i], dt)) act = 1;
  return act;
}

int mui_tick(MuiEngine *e, float dt_ms) {
  if (!e->root) return 0;
  int act = tick_node(e, e->root, dt_ms);
  if (act) e->root->needs_layout = 1;   // щоб mui_layout перебудував display list
  return act;
}

MuiEngine *mui_create(MuiMeasureFn measure, void *user) {
  MuiEngine *e = calloc(1, sizeof *e); e->pal = &PAL_LIGHT; e->alpha = 1.f; e->measure = measure; e->user = user; return e;
}
void mui_destroy(MuiEngine *e) { node_free(e->root); free(e->cmds); free(e); }
