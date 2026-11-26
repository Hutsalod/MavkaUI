// Хост-імітація: скомпільований застосунок + рушій, без VM Мавки.
#include "../mavkaui.h"
#include "../app_api.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void measure(const char *t, float size, int bold, float *w, float *h, void *u) {
  (void)bold; (void)u; int n = 0;
  for (const unsigned char *p = (const unsigned char *)t; *p; p++) if ((*p & 0xC0) != 0x80) n++;
  *w = n * size * 0.5f; *h = size * 1.2f;
}
static int has_text(MuiEngine *e, const char *s) {
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);
  for (size_t i = 0; i < cnt; i++) if (c[i].text && !strcmp(c[i].text, s)) return 1;
  return 0;
}
static void frame(MuiEngine *e) { int ch = mui_set_root(e, app_build()); (void)ch; mui_layout(e, 390, 844); }

int main(void) {
  MuiEngine *e = mui_create(measure, NULL);
  app_init();
  frame(e);
  assert(has_text(e, "Лічильник") && has_text(e, "3") && has_text(e, "Додати +1"));
  float x, y, w, h; assert(mui_take_dirty_rect(e, &x, &y, &w, &h));

  app_event("додати"); frame(e);
  assert(has_text(e, "4") && !has_text(e, "3"));
  assert(mui_stats_laid_out(e) == 3);                       // інкрементальний layout
  assert(mui_take_dirty_rect(e, &x, &y, &w, &h) && w < 100 && h < 100);

  app_event("додати"); app_event("додати"); frame(e);
  assert(has_text(e, "6"));
  app_event("скинути"); frame(e);
  assert(has_text(e, "0"));
  app_event("невідома"); frame(e);                          // невідома подія не ламає
  assert(has_text(e, "0"));

  // hit-test на кнопці «Додати +1» запускає подію
  size_t cnt; const MuiCmd *c = mui_display_list(e, &cnt);
  for (size_t i = 0; i < cnt; i++) if (c[i].type == MUI_RECT && c[i].radius > 0) {
    const char *ev = mui_hit_test(e, c[i].x + c[i].w / 2, c[i].y + c[i].h / 2);
    assert(ev && !strcmp(ev, "додати")); app_event(ev); frame(e); break;
  }
  assert(has_text(e, "1"));
  mui_destroy(e);
  puts("СКОМПІЛЬОВАНИЙ ЗАСТОСУНОК: УСІ ТЕСТИ ПРОЙШЛИ");
  return 0;
}
