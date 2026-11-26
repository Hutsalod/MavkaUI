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

int main(void) {
  MuiEngine *e = mui_create(measure, NULL);
  app_init(); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  int long_lines = 0; float left_x = -1, right_end = -1;
  for (size_t i = 0; i < n; i++) if (c[i].text) {
    if (c[i].size == 16.f && c[i].w > 100 && strcmp(c[i].text, "Готово") && strcmp(c[i].text, "Ліворуч") && strcmp(c[i].text, "Праворуч")) long_lines++;
    if (!strcmp(c[i].text, "Ліворуч")) left_x = c[i].x;
    if (!strcmp(c[i].text, "Праворуч")) right_end = c[i].x + c[i].w;
  }
  printf("рядків довгого тексту: %d; Ліворуч x=%.1f; Праворуч кінець=%.1f\n", long_lines, left_x, right_end);
  assert(long_lines >= 3);
  assert(left_x >= 0 && left_x < 1.f && right_end > 389.f);   // "між" розносить до країв
  mui_destroy(e);
  puts("ПРОФІЛЬ (FLEX + ПЕРЕНОС): ТЕСТИ ПРОЙШЛИ");
  return 0;
}
