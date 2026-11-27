// Спільне для порівняльних тестів VM ↔ скомпільований режим: вимірювач тексту, «усталення» анімацій і
// канонічний друк display list (однаковий для обох режимів, щоб порівнювати їх diff-ом).
#ifndef FRAME_DUMP_H
#define FRAME_DUMP_H
#include <stdio.h>
#include <string.h>
#include "mavkaui.h"

#define DUMP_W 390
#define DUMP_H 844

static void dump_measure(const char *t, float size, int bold, float *w, float *h, void *u) {
  (void)bold; (void)u; int n = 0;
  for (const unsigned char *p = (const unsigned char *)t; *p; p++) if ((*p & 0xC0) != 0x80) n++;
  *w = n * size * 0.5f; *h = size * 1.2f;
}
static void dump_settle(MuiEngine *e) {
  mui_layout(e, DUMP_W, DUMP_H);
  for (int i = 0; i < 200 && mui_tick(e, 50); i++) mui_layout(e, DUMP_W, DUMP_H);
  mui_layout(e, DUMP_W, DUMP_H);
}
static void dump_list(MuiEngine *e, FILE *out) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) {
    if (c[i].type == MUI_CLIP) fprintf(out, "CLIP %.1f %.1f %.1f %.1f\n", c[i].x, c[i].y, c[i].w, c[i].h);
    else if (c[i].type == MUI_CLIP_END) fprintf(out, "CLIP_END\n");
    else if (c[i].type == MUI_RECT) fprintf(out, "RECT %.1f %.1f %.1f %.1f %08X r=%.1f\n", c[i].x, c[i].y, c[i].w, c[i].h, c[i].color, c[i].radius);
    else fprintf(out, "TEXT %.1f %.1f %08X %.0f b=%d \"%s\"\n", c[i].x, c[i].y, c[i].color, c[i].size, c[i].bold, c[i].text ? c[i].text : "");
  }
}
#endif
