#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "app_api.h"
#include "mavkaui.h"

static void measure(const char *t, float size, int bold, float *w, float *h, void *u) {
  (void)bold; (void)u; int n = 0;
  for (const unsigned char *p = (const unsigned char *)t; *p; p++) if ((*p & 0xC0) != 0x80) n++;
  *w = n * size * 0.5f; *h = size * 1.2f;
}
static MuiEngine *e;
static void settle(void) { mui_layout(e, 390, 844); for (int i = 0; i < 100 && mui_tick(e, 50); i++) mui_layout(e, 390, 844); mui_layout(e, 390, 844); }
static void rebuild(void) { mui_set_root(e, app_build()); settle(); }
static const MuiCmd *text(const char *s) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, s)) return &c[i];
  return NULL;
}
static int count_color(uint32_t col) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n); int k = 0;
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].color == col) k++;
  return k;
}
static void tap(const MuiCmd *t, const char *want) {            // тап по підпису віджета
  const char *ev = mui_hit_test(e, t->x + 2, t->y + 2);
  assert(ev && !strcmp(ev, want)); app_event(ev); rebuild();
}

int main(void) {
  e = mui_create(measure, NULL);
  app_init(); rebuild();
  assert(text("НОВЕ") && text("Звук") && text("Сповіщення"));
  assert(count_color(0xFFD0D7E2) == 2);                         // два роздільники
  int on0 = count_color(0xFF0057B7);                            // кнопка + увімкнений перемикач + заповнений прогрес
  tap(text("Звук"), "звук");                                    // вимкнули звук
  assert(count_color(0xFF0057B7) == on0 - 1);
  tap(text("Сповіщення"), "сповіщення");                        // прапорець увімкнено: з'явилась галочка
  assert(text("✓"));
  assert(count_color(0xFF0057B7) == on0);
  // прогрес: ширина заповнення росте після "Гучніше"
  size_t n; const MuiCmd *c = mui_display_list(e, &n); float w1 = 0;
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].color == 0xFF0057B7 && c[i].h == 8) w1 = c[i].w;
  assert(w1 > 100);
  const MuiCmd *btn = text("Гучніше"); app_event("гучніше"); rebuild(); (void)btn;
  assert(text("Гучність: 4 з 10"));
  c = mui_display_list(e, &n); float w2 = 0;
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].color == 0xFF0057B7 && c[i].h == 8) w2 = c[i].w;
  printf("прогрес: %.1f -> %.1f\n", w1, w2);
  assert(w2 > w1);
  mui_destroy(e);
  puts("НАЛАШТУВАННЯ (НОВІ ВІДЖЕТИ): ТЕСТИ ПРОЙШЛИ");
  return 0;
}
