// Вивід Машини Мавки (кадри дерева, розділені «кінець_кадру») -> рушій; друкує підсумковий кадр.
#include <stdlib.h>
#include "frame_dump.h"

int main(int argc, char **argv) {
  if (argc < 2) return 2;
  FILE *f = fopen(argv[1], "r"); if (!f) return 2;
  MuiEngine *e = mui_create(dump_measure, NULL);
  char line[8192]; char *tree = malloc(1); size_t len = 0; tree[0] = 0; int frames = 0;
  while (fgets(line, sizeof line, f)) {
    if (!strcmp(line, "кінець_кадру\n") || !strcmp(line, "кінець_кадру")) {
      mui_set_tree(e, tree); dump_settle(e); frames++;
      len = 0; tree[0] = 0;
    } else { size_t l = strlen(line); tree = realloc(tree, len + l + 1); memcpy(tree + len, line, l + 1); len += l; }
  }
  fclose(f);
  if (!frames) { fprintf(stderr, "немає жодного кадру\n"); return 1; }
  dump_list(e, stdout);
  mui_destroy(e); free(tree);
  return 0;
}
