// MavkaUI engine: переносимий рушій.
// Дерево (текст) -> reconcile -> layout за обмеженнями -> display list -> hit-test.
// Платформа лише вимірює текст і малює display list.
#ifndef MAVKAUI_H
#define MAVKAUI_H
#include <stddef.h>
#include <stdint.h>

typedef struct MuiEngine MuiEngine;
typedef struct Node MuiNode;

// MUI_CLIP/MUI_CLIP_END: обрізання (scissor) за прямокутником x,y,w,h — для прокрутки.
typedef enum { MUI_RECT = 1, MUI_TEXT = 2, MUI_CLIP = 3, MUI_CLIP_END = 4 } MuiCmdType;

typedef struct {
  MuiCmdType type;
  float x, y, w, h;      // абсолютні координати
  uint32_t color;        // 0xAARRGGBB
  float radius;          // для RECT
  const char *text;      // для TEXT (UTF-8, живе до наступного set_tree)
  float size;            // для TEXT
  int bold;              // для TEXT
} MuiCmd;

// Платформа вимірює текст.
typedef void (*MuiMeasureFn)(const char *text, float size, int bold,
                             float *w, float *h, void *user);

MuiEngine *mui_create(MuiMeasureFn measure, void *user);
void mui_destroy(MuiEngine *e);

// Нове дерево віджетів (рядки з відступом 2 пробіли). Робить reconcile зі старим.
// Повертає кількість вузлів, які створено або змінено (0 = нічого не змінилось).
int mui_set_tree(MuiEngine *e, const char *tree_text);

// Побудова дерева напряму (для скомпільованих застосунків). Рушій забирає володіння вузлами.
// kind: "екран" | "колонка" | "рядок" | "відступ" | "текст" | "великий_текст" | "кнопка"
MuiNode *mui_node_new(const char *kind, const char *arg, const char *event);
void mui_node_add(MuiNode *parent, MuiNode *child);
int mui_set_root(MuiEngine *e, MuiNode *screen);  // reconcile, як mui_set_tree

// Layout на вікно width x height і побудова display list.
void mui_layout(MuiEngine *e, float width, float height);
const MuiCmd *mui_display_list(MuiEngine *e, size_t *count);

// Прокрутка: зсув на dy (пікселі) найглибшого списку під точкою. 1 — зсув змінився (тоді викликати mui_layout).
int mui_scroll(MuiEngine *e, float x, float y, float dy);

// Подія кнопки під точкою (x, y) або NULL.
const char *mui_hit_test(MuiEngine *e, float x, float y);

// Анімації: просунути на dt_ms. 1 — ще є що анімувати (платформа викликає mui_layout і перемальовує
// кадр на наступному vsync); 0 — все спокійно. mui_tick(e, 0) лише перевіряє, чи є анімації.
// Анімуються: перемикач, смуга прогресу, перехід екрана при появі/зникненні стрілки «назад».
int mui_tick(MuiEngine *e, float dt_ms);

// Текстове поле під точкою: повертає його подію і поточне значення (платформа показує клавіатуру
// і на кожну зміну тексту викликає app_event_text(подія, текст)). NULL, якщо під точкою немає поля.
const char *mui_hit_field(MuiEngine *e, float x, float y, const char **value);

// Інкрементальність: брудний прямокутник (що треба перемалювати) і лічильник перерахованих вузлів.
int mui_take_dirty_rect(MuiEngine *e, float *x, float *y, float *w, float *h);  // 1, якщо є що перемальовувати
int mui_stats_laid_out(MuiEngine *e);  // скільки вузлів перераховано в останньому mui_layout

#endif
