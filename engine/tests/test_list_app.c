// Тест скомпільованої «Стрічки»: список, прокрутка, додавання елементів.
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

static int count_items(MuiEngine *e) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n); int k = 0;
  for (size_t i = 0; i < n; i++) if (c[i].text && !strncmp(c[i].text, "Елемент", strlen("Елемент"))) k++;
  return k;
}

int main(void) {
  MuiEngine *e = mui_create(measure, NULL);
  app_init(); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  int v = count_items(e); printf("видимих: %d\n", v);
  assert(v > 10 && v < 20);                       // з 20 елементів малюється лише видима частина
  assert(mui_scroll(e, 200, 300, 200) == 1); mui_layout(e, 390, 844);
  assert(count_items(e) > 10);
  app_event("додати"); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  size_t n; const MuiCmd *c = mui_display_list(e, &n); int ok = 0;
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, "Усього: 25")) ok = 1;
  assert(ok);
  app_event("скинути"); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  mui_destroy(e);
  puts("СТРІЧКА: ТЕСТИ ПРОЙШЛИ");
  return 0;
}
