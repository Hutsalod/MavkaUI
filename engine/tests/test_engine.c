#include "../mavkaui.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

// Штучне вимірювання: ширина = кількість символів UTF-8 * size * 0.5
static void measure(const char *t, float size, int bold, float *w, float *h, void *u) {
  (void)bold; (void)u; int n = 0;
  for (const unsigned char *p = (const unsigned char *)t; *p; p++) if ((*p & 0xC0) != 0x80) n++;
  *w = n * size * 0.5f; *h = size * 1.2f;
}

static const char *TREE3 =
  "екран Лічильник\n  колонка\n    відступ 40\n    текст Ви натиснули:\n"
  "    великий_текст 3\n    відступ 24\n    кнопка Додати +1 @додати\n    кнопка Скинути @скинути\n";
static const char *TREE4 =
  "екран Лічильник\n  колонка\n    відступ 40\n    текст Ви натиснули:\n"
  "    великий_текст 4\n    відступ 24\n    кнопка Додати +1 @додати\n    кнопка Скинути @скинути\n";

static int count_prefix(MuiEngine *e, const char *pre) {
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt); int n = 0;
  for (size_t i = 0; i < cnt; i++) if (c[i].text && !strncmp(c[i].text, pre, strlen(pre))) n++;
  return n;
}
static const MuiCmd *find_text(MuiEngine *e, const char *t) {
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);
  for (size_t i = 0; i < cnt; i++) if (c[i].text && !strcmp(c[i].text, t)) return &c[i];
  return NULL;
}

static void test_scroll(void) {
  char tree[8192]; int off = snprintf(tree, sizeof tree, "екран Стрічка\n  колонка\n    текст Усього: 30\n    розтягнути\n      прокрутка\n");
  for (int i = 1; i <= 30; i++) off += snprintf(tree + off, sizeof tree - off, "        поля 14\n          текст Елемент %d\n", i);
  snprintf(tree + off, sizeof tree - off, "    рядок\n      кнопка Додати @додати\n");

  MuiEngine *e = mui_create(measure, NULL);
  mui_set_tree(e, tree); mui_layout(e, 390, 844);
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);

  // clip = в'юпорт списку: 844 - шапка 56 - текст 19.2 - рядок кнопки 56
  const MuiCmd *clip = NULL; for (size_t i = 0; i < cnt; i++) if (c[i].type == MUI_CLIP) clip = &c[i];
  assert(clip); printf("в'юпорт списку: y=%.1f h=%.1f\n", clip->y, clip->h);
  assert(clip->h > 712.7f && clip->h < 712.9f);
  int vis = count_prefix(e, "Елемент");
  printf("видимих елементів з 30: %d\n", vis);
  assert(vis >= 14 && vis <= 17);     // решта відсікається без малювання
  assert(find_text(e, "Елемент 1") && !find_text(e, "Елемент 30"));
  { float a, b, cc, d; mui_take_dirty_rect(e, &a, &b, &cc, &d); }

  // скрол жестом
  float y1 = find_text(e, "Елемент 5")->y;
  assert(mui_scroll(e, 200, 300, 100) == 1);
  mui_layout(e, 390, 844);
  float y2 = find_text(e, "Елемент 5")->y;
  printf("скрол +100: Елемент 5 зсунувся з y=%.1f до y=%.1f\n", y1, y2);
  assert(y1 - y2 > 99.9f && y1 - y2 < 100.1f);
  assert(!find_text(e, "Елемент 1"));              // вийшов угору
  assert(mui_stats_laid_out(e) == 0);              // скрол не перераховує layout
  { float a, b, cc, d; assert(mui_take_dirty_rect(e, &a, &b, &cc, &d)); }

  // обмеження до кінця списку
  assert(mui_scroll(e, 200, 300, 1e6f) == 1); mui_layout(e, 390, 844);
  assert(find_text(e, "Елемент 30"));
  assert(mui_scroll(e, 200, 300, 500) == 0);       // далі нікуди
  assert(mui_scroll(e, 200, 62, 50) == 0);         // точка поза списком (шапка/текст)

  // hit-test: кнопка під списком працює, елементи списку — ні
  assert(!mui_hit_test(e, 200, 300));
  c = mui_display_list(e, &cnt);
  for (size_t i = 0; i < cnt; i++) if (c[i].type == MUI_RECT && c[i].radius > 0) {
    const char *ev = mui_hit_test(e, c[i].x + c[i].w / 2, c[i].y + c[i].h / 2);
    assert(ev && !strcmp(ev, "додати")); break;
  }
  // кількість команд clip збалансована
  int depth = 0; for (size_t i = 0; i < cnt; i++) { if (c[i].type == MUI_CLIP) depth++; if (c[i].type == MUI_CLIP_END) depth--; }
  assert(depth == 0);
  mui_destroy(e);
  puts("ПРОКРУТКА, РОЗТЯГНУТИ, ПОЛЯ: ТЕСТИ ПРОЙШЛИ");
}

static void test_stack_card(void) {
  MuiEngine *e = mui_create(measure, NULL);
  mui_set_tree(e, "екран С\n  колонка\n    картка\n      стек\n        текст Низ\n        кнопка Верх @верх\n");
  mui_layout(e, 390, 844);
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);
  const MuiCmd *card = NULL; for (size_t i = 1; i < cnt; i++) if (c[i].type == MUI_RECT && c[i].color == 0xFFE8EEF7) card = &c[i];
  assert(card && card->radius == 12);
  const MuiCmd *low = find_text(e, "Низ"), *top = find_text(e, "Верх");
  assert(low && top);
  // обидва діти в межах картки, тап по кнопці (вона зверху) дає подію
  assert(low->x >= card->x && top->x + top->w <= card->x + card->w + 0.1f);
  const char *ev = mui_hit_test(e, top->x + 2, top->y + 2);
  assert(ev && !strcmp(ev, "верх"));
  mui_destroy(e);
  puts("СТЕК, КАРТКА: ТЕСТИ ПРОЙШЛИ");
}

static void test_field(void) {
  MuiEngine *e = mui_create(measure, NULL);
  mui_set_tree(e, "екран П\n  колонка\n    кнопка Ок @ок\n");
  MuiNode *scr = mui_node_new("екран", "П", ""), *col = mui_node_new("колонка", "", "");
  MuiNode *f = mui_node_new("поле", "Імʼя\x1f", "ім"); mui_node_add(col, f); mui_node_add(scr, col);
  mui_set_root(e, scr); mui_layout(e, 390, 844);
  assert(find_text(e, "Імʼя"));                       // підказка видна, поки поле порожнє
  const MuiCmd *t = find_text(e, "Імʼя");
  const char *val = "?"; const char *ev = mui_hit_field(e, t->x + 3, t->y + 3, &val);
  assert(ev && !strcmp(ev, "ім") && !strcmp(val, ""));
  assert(!mui_hit_test(e, t->x + 3, t->y + 3));       // поле — не кнопка
  // введено текст
  MuiNode *scr2 = mui_node_new("екран", "П", ""), *col2 = mui_node_new("колонка", "", "");
  mui_node_add(col2, mui_node_new("поле", "Імʼя\x1fОлег", "ім")); mui_node_add(scr2, col2);
  assert(mui_set_root(e, scr2) > 0); mui_layout(e, 390, 844);
  assert(find_text(e, "Олег") && !find_text(e, "Імʼя"));
  mui_destroy(e);
  puts("ПОЛЕ: ТЕСТИ ПРОЙШЛИ");
}

static void test_flex_wrap(void) {
  MuiEngine *e = mui_create(measure, NULL);
  // 1) вирівнювання: рядок на всю ширину, кнопки по краях ("між") і по центру
  mui_set_tree(e, "екран А\n  колонка центр,початок,10\n    рядок між,центр,0\n      текст Ліво\n      текст Право\n    текст Низ\n");
  mui_layout(e, 400, 800);
  const MuiCmd *l = find_text(e, "Ліво"), *r = find_text(e, "Право"), *d = find_text(e, "Низ");
  assert(l && r && d);
  assert(l->x < 1.f && r->x + r->w > 399.f);                    // між: притиснуті до країв
  float gap_y = d->y - l->y; printf("колонка центр: Ліво y=%.1f, Низ y=%.1f\n", l->y, d->y);
  assert(l->y > 100.f && gap_y > 10.f && gap_y < 40.f);         // по центру висоти вікна, проміжок 10
  assert(d->x < 1.f);                                           // поперечна "початок"
  mui_destroy(e);

  // 2) перенос тексту
  e = mui_create(measure, NULL);
  mui_set_tree(e, "екран Т\n  колонка\n    текст Це досить довгий текст який має перенестись на кілька рядків у вузькому вікні\n");
  mui_layout(e, 200, 800);
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt); int lines = 0; float maxw = 0, y0 = -1, y1 = -1;
  for (size_t i = 0; i < cnt; i++) if (c[i].type == MUI_TEXT && c[i].y > 60) { lines++; if (c[i].w > maxw) maxw = c[i].w; if (y0 < 0) y0 = c[i].y; y1 = c[i].y; }
  printf("рядків після переносу: %d, найширший: %.1f\n", lines, maxw);
  assert(lines >= 3 && maxw <= 200.f && y1 > y0);
  mui_destroy(e);
  puts("FLEX І ПЕРЕНОС ТЕКСТУ: ТЕСТИ ПРОЙШЛИ");
}

static MuiNode *mk_screen(const char *title, const char *back, MuiNode *child) {
  MuiNode *scr = mui_node_new("екран", title, back); MuiNode *col = mui_node_new("колонка", "", "");
  mui_node_add(col, child); mui_node_add(scr, col); return scr;
}
static float knob_x(MuiEngine *e) {       // x білого кружка перемикача (22x22, радіус 11)
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].w == 22 && c[i].h == 22 && c[i].radius == 11) return c[i].x;
  return -1;
}

static void test_animation(void) {
  MuiEngine *e = mui_create(measure, NULL);
  // перший показ — без анімації
  mui_set_root(e, mk_screen("А", "", mui_node_new("перемикач", "Звук\x1f" "0", "з"))); mui_layout(e, 390, 844);
  float off = knob_x(e);
  assert(mui_tick(e, 0) == 0);                                   // нічого не анімується
  // вмикаємо: кружок їде поступово
  mui_set_root(e, mk_screen("А", "", mui_node_new("перемикач", "Звук\x1f" "1", "з"))); mui_layout(e, 390, 844);
  assert(knob_x(e) == off);                                       // ще на старому місці
  assert(mui_tick(e, 0) == 1);                                    // але анімація запланована
  assert(mui_tick(e, 60) == 1); mui_layout(e, 390, 844);
  float mid = knob_x(e); printf("кружок: %.1f -> %.1f (60 мс)\n", off, mid);
  assert(mid > off + 1 && mid < off + 20);                        // посередині шляху
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) {}
  mui_layout(e, 390, 844);
  assert(knob_x(e) > off + 19.9f && knob_x(e) < off + 20.1f);    // дійшов
  assert(mui_tick(e, 16) == 0);                                   // і зупинилась
  mui_destroy(e);

  // перехід екрана: поява стрілки «назад» запускає заїзд справа, зникнення — зліва
  e = mui_create(measure, NULL);
  mui_set_root(e, mk_screen("Головна", "", mui_node_new("текст", "x", ""))); mui_layout(e, 390, 844);
  mui_set_root(e, mk_screen("Сторінка", "назад", mui_node_new("текст", "x", ""))); mui_layout(e, 390, 844);
  size_t n; const MuiCmd *c = mui_display_list(e, &n); float x0 = -1;
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, "Сторінка")) x0 = c[i].x;
  printf("заголовок на старті переходу: x=%.1f\n", x0);
  assert(x0 > 300);                                               // за правим краєм (заїжджає справа)
  assert(mui_tick(e, 130) == 1); mui_layout(e, 390, 844);
  c = mui_display_list(e, &n); float x1 = -1;
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, "Сторінка")) x1 = c[i].x;
  assert(x1 < x0 && x1 > 52);                                     // їде до кінцевої позиції
  assert(!mui_hit_test(e, 20, 28));                               // стрілка зсунута разом із екраном
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) {}
  mui_layout(e, 390, 844);
  c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, "Сторінка")) x1 = c[i].x;
  assert(x1 > 51.9f && x1 < 52.1f);                               // 52 = відступ заголовка біля стрілки
  const char *ev = mui_hit_test(e, 20, 28); assert(ev && !strcmp(ev, "назад"));
  // назад: екран заїжджає зліва
  mui_set_root(e, mk_screen("Головна", "", mui_node_new("текст", "x", ""))); mui_layout(e, 390, 844);
  c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, "Головна")) x0 = c[i].x;
  assert(x0 < 0);
  mui_destroy(e);
  puts("АНІМАЦІЇ (перемикач, перехід екрана): ТЕСТИ ПРОЙШЛИ");
}

// ---------- Перехід між вікнами ----------
static MuiNode *mk_tr(const char *kind, const char *key, MuiNode *child) {
  char arg[128]; snprintf(arg, sizeof arg, "%s\x1f" "300\x1f%s", kind, key);
  MuiNode *t = mui_node_new("перехід", arg, ""); mui_node_add(t, child); return t;
}
static float title_x(MuiEngine *e, const char *title, uint32_t *color) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, title)) { if (color) *color = c[i].color; return c[i].x; }
  return -9999;
}
static MuiNode *ex(MuiNode *c) { MuiNode *x = mui_node_new("розтягнути", "", ""); mui_node_add(x, c); return x; }
static void test_transition(void) {
  MuiEngine *e = mui_create(measure, NULL);
  // перший показ і та сама позиція — без анімації
  mui_set_root(e, mk_tr("зсув", "A", mk_screen("Перша", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 0) == 0);
  mui_set_root(e, mk_tr("зсув", "A", mk_screen("Перша", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 0) == 0);
  float rest = title_x(e, "Перша", NULL);

  // зсув: новий ключ -> нове заїжджає справа, старе (знімок) трохи їде вліво
  mui_set_root(e, mk_tr("зсув", "B", mk_screen("Друга", "назад", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 0) == 1);
  assert(title_x(e, "Друга", NULL) > 300);                       // за правим краєм
  assert(title_x(e, "Перша", NULL) == rest);                     // знімок ще на місці
  assert(mui_tick(e, 130) == 1); mui_layout(e, 390, 844);
  float nx = title_x(e, "Друга", NULL), gx = title_x(e, "Перша", NULL);
  printf("перехід: нове x=%.1f, старе x=%.1f\n", nx, gx);
  assert(nx < 300 && nx > 52 && gx < rest && gx > rest - 120);
  assert(!mui_hit_test(e, 20, 28));                               // тапи ігноруються під час переходу
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) {}
  mui_layout(e, 390, 844);
  assert(title_x(e, "Перша", NULL) == -9999);                    // знімок зник
  assert(title_x(e, "Друга", NULL) > 51.9f && title_x(e, "Друга", NULL) < 52.1f);
  assert(mui_tick(e, 16) == 0);                                   // спокій

  // стрілка «назад» усередині Переходу не запускає власну анімацію екрана
  mui_set_root(e, mk_tr("зсув", "B", mk_screen("Друга", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 0) == 0);

  // згасання: нове проявляється (прозорість росте), старе лишається під ним
  mui_set_root(e, mk_tr("згасання", "C", mk_screen("Третя", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  uint32_t col0, col1;
  assert(title_x(e, "Третя", &col0) > -9000 && title_x(e, "Друга", NULL) > -9000);
  assert((col0 >> 24) == 0);                                      // на старті повністю прозоре
  assert(mui_tick(e, 150) == 1); mui_layout(e, 390, 844);
  title_x(e, "Третя", &col1);
  printf("згасання: альфа %u -> %u\n", col0 >> 24, col1 >> 24);
  assert((col1 >> 24) > 0 && (col1 >> 24) < 255);
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) {}
  mui_layout(e, 390, 844);
  title_x(e, "Третя", &col1); assert((col1 >> 24) == 255);

  // зворотний зсув: знімок виїжджає вправо поверх нового
  mui_set_root(e, mk_tr("зсув_назад", "D", mk_screen("Четверта", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 130) == 1); mui_layout(e, 390, 844);
  assert(title_x(e, "Третя", NULL) > rest);                       // старе поїхало вправо
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) {}

  // «без» — миттєво
  mui_set_root(e, mk_tr("без", "E", mk_screen("П'ята", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  assert(mui_tick(e, 0) == 0 && title_x(e, "Четверта", NULL) == -9999);

  // нова зміна під час анімації: попередній знімок відкидається без витоків (перевіряє ASan)
  mui_set_root(e, mk_tr("карусель", "F", mk_screen("Шоста", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  mui_tick(e, 50); mui_layout(e, 390, 844);
  mui_set_root(e, mk_tr("карусель", "G", mk_screen("Сьома", "", mui_node_new("текст", "x", "")))); mui_layout(e, 390, 844);
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) { mui_layout(e, 390, 844); }
  mui_layout(e, 390, 844);
  assert(title_x(e, "Сьома", NULL) > 15.9f && title_x(e, "Сьома", NULL) < 16.1f);
  mui_destroy(e);

  // прокрутка нового вікна починається з нуля
  e = mui_create(measure, NULL);
  MuiNode *sc = mui_node_new("прокрутка", "", "");
  for (int i = 0; i < 120; i++) mui_node_add(sc, mui_node_new("текст", "рядок", ""));
  mui_set_root(e, mk_tr("зсув", "A", mk_screen("А", "", ex(sc)))); mui_layout(e, 390, 844);
  assert(mui_scroll(e, 200, 300, 500)); mui_layout(e, 390, 844);
  sc = mui_node_new("прокрутка", "", "");
  for (int i = 0; i < 120; i++) mui_node_add(sc, mui_node_new("текст", "рядок", ""));
  mui_set_root(e, mk_tr("зсув", "B", mk_screen("Б", "", ex(sc)))); mui_layout(e, 390, 844);
  for (int i = 0; i < 20 && mui_tick(e, 50); i++) mui_layout(e, 390, 844);
  mui_layout(e, 390, 844);
  assert(mui_scroll(e, 200, 300, -1) == 0);                       // вже нагорі
  mui_destroy(e);
}

// Кнопка з власним кольором і кнопка, що заповнює висоту рядка в Розтягнути
static int has_rect(MuiEngine *e, uint32_t color, float minh) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].color == color && c[i].h >= minh) return 1;
  return 0;
}
static void test_button_color(void) {
  MuiEngine *e = mui_create(measure, NULL);
  mui_set_tree(e, "екран К\n  колонка\n    розтягнути\n      кнопка Так^^#16A34A @так\n    кнопка Ні @ні\n");
  mui_layout(e, 390, 844);
  assert(has_rect(e, 0xFF16A34A, 200));      // свій колір, висота заповнює залишок
  assert(has_rect(e, 0xFF0057B7, 40));       // без кольору — колір теми
  const char *ev = mui_hit_test(e, 20, 300); assert(ev && !strcmp(ev, "так"));
  mui_set_tree(e, "екран К\n  колонка\n    розтягнути\n      кнопка Так^^#DC2626 @так\n    кнопка Ні @ні\n");
  mui_layout(e, 390, 844);
  assert(has_rect(e, 0xFFDC2626, 200) && !has_rect(e, 0xFF16A34A, 1));   // зміна кольору оновлює вузол
  mui_destroy(e);
  puts("КНОПКА З КОЛЬОРОМ: ТЕСТИ ПРОЙШЛИ");
}

int main(void) {
  test_animation();
  test_transition();
  test_flex_wrap();
  test_scroll();
  test_field();
  test_stack_card();
  MuiEngine *e = mui_create(measure, NULL);
  int n = mui_set_tree(e, TREE3);
  printf("перше дерево: %d вузлів створено\n", n);
  mui_layout(e, 390, 844);
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);
  for (size_t i = 0; i < cnt; i++)
    printf("%s x=%.1f y=%.1f w=%.1f h=%.1f %s\n", c[i].type == MUI_RECT ? "RECT" : "TEXT",
           c[i].x, c[i].y, c[i].w, c[i].h, c[i].text ? c[i].text : "");
  assert(cnt == 9);  // фон теми + bar+title, 2 тексти, 2 кнопки*2

  { float a, b, cc, d; assert(mui_take_dirty_rect(e, &a, &b, &cc, &d)); assert(cc == 390 && d == 844); }  // перший кадр — весь екран
  // великий текст по центру: x ≈ (390 - w)/2
  for (size_t i = 0; i < cnt; i++) if (c[i].text && !strcmp(c[i].text, "3")) {
    float expect = (390 - c[i].w) / 2; assert(c[i].x > expect - 0.5f && c[i].x < expect + 0.5f);
  }
  // hit-test: центр першої кнопки
  float bx = 0, by = 0;
  for (size_t i = 0; i < cnt; i++) if (c[i].type == MUI_RECT && c[i].radius > 0) { bx = c[i].x + c[i].w / 2; by = c[i].y + c[i].h / 2; break; }
  const char *ev = mui_hit_test(e, bx, by);
  printf("hit кнопки -> %s\n", ev ? ev : "(нічого)");
  assert(ev && !strcmp(ev, "додати"));
  assert(mui_hit_test(e, 5, 700) == NULL);  // порожнє місце

  // reconcile: змінився лише один вузол
  int ch = mui_set_tree(e, TREE4);
  printf("reconcile: змінено %d вузол(ів)\n", ch);
  assert(ch == 1);
  assert(mui_set_tree(e, TREE4) == 0);  // те саме дерево -> нічого не змінилось
  mui_layout(e, 390, 844); c = mui_display_list(e, &cnt);
  {
    // інкрементальність: перерахувались лише змінений вузол і його предки (екран, колонка, великий текст)
    printf("перераховано вузлів: %d (з 9)\n", mui_stats_laid_out(e));
    assert(mui_stats_laid_out(e) == 3);
    float dx, dy, dw, dh;
    assert(mui_take_dirty_rect(e, &dx, &dy, &dw, &dh));
    printf("брудний прямокутник: x=%.1f y=%.1f w=%.1f h=%.1f\n", dx, dy, dw, dh);
    assert(dh < 100 && dw < 100);   // лише цифра, а не весь екран
    assert(!mui_take_dirty_rect(e, &dx, &dy, &dw, &dh));  // прапор очищено
  }
  int found = 0; for (size_t i = 0; i < cnt; i++) if (c[i].text && !strcmp(c[i].text, "4")) found = 1;
  assert(found);
  mui_destroy(e);
  test_button_color();
  puts("ВСІ ТЕСТИ ПРОЙШЛИ");
  return 0;
}
