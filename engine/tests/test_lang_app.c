// Розширення мови: і/або/не, перебрати…як, перервати/перестрибнути, індексація, словники.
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
  app_init(); app_event("ок");
  mui_set_root(e, app_build()); mui_layout(e, 2000, 800);
  size_t n; const MuiCmd *c = mui_display_list(e, &n); const char *got = NULL;
  for (size_t i = 0; i < n; i++) if (c[i].text && strstr(c[i].text, "сума")) got = c[i].text;
  printf("результат: %s\n", got ? got : "(немає)");
  assert(got && !strcmp(got, "а у (1;10); або працює; сума=8; всього=160; другий=2; немає=недійсне; довжина=5; код=43; зріз=ав; латиниця=12 код=1"));
  mui_destroy(e);
  puts("МОВА (і/або/не, перебрати, словники): ТЕСТИ ПРОЙШЛИ");
  return 0;
}
