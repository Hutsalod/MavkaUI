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
static int has(MuiEngine *e, const char *s) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].text && !strcmp(c[i].text, s)) return 1;
  return 0;
}

int main(void) {
  MuiEngine *e = mui_create(measure, NULL);
  app_init(); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  assert(has(e, "Введіть ім'я") && has(e, "Ваше ім'я"));
  app_event_text("ім'я", "Олег"); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  assert(has(e, "Привіт, Олег!") && has(e, "Олег") && !has(e, "Ваше ім'я"));
  app_event("скинути"); mui_set_root(e, app_build()); mui_layout(e, 390, 844);
  assert(has(e, "Введіть ім'я") && has(e, "Ваше ім'я"));
  mui_destroy(e);
  puts("НОТАТКИ: ТЕСТИ ПРОЙШЛИ");
  return 0;
}
