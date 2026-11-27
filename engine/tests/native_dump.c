// Скомпільований застосунок: програє події з файлу й друкує підсумковий кадр (для порівняння з VM).
#include <stdlib.h>
#include "app_api.h"
#include "frame_dump.h"

static MuiEngine *e;
static void rebuild(void) { mui_set_root(e, app_build()); dump_settle(e); }

int main(int argc, char **argv) {
  if (argc < 2) return 2;
  e = mui_create(dump_measure, NULL);
  app_init(); rebuild();
  FILE *f = fopen(argv[1], "r"); if (!f) return 2;
  char line[4096], ev[4096];
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!strcmp(line, "~~")) {                       // ввід у поле: подія, потім текст з префіксом "="
      if (!fgets(ev, sizeof ev, f) || !fgets(line, sizeof line, f)) break;
      ev[strcspn(ev, "\r\n")] = 0; line[strcspn(line, "\r\n")] = 0;
      app_event_text(ev, line + 1);
    } else app_event(line);
    rebuild();
  }
  fclose(f);
  dump_list(e, stdout);
  mui_destroy(e);
  return 0;
}
