// Тест галереї: навігація (вкладки, стрілка «назад», сторінки) і наявність усіх віджетів.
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
static int has_color(uint32_t col) {
  size_t n; const MuiCmd *c = mui_display_list(e, &n);
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_RECT && c[i].color == col) return 1;
  return 0;
}
// Тап по тексту (як палець): hit-test -> подія -> перебудова.
static void tap_text(const char *label, const char *want_event) {
  const MuiCmd *t = text(label); assert(t && "немає тексту для тапу");
  const char *ev = mui_hit_test(e, t->x + t->w / 2, t->y + t->h / 2);
  if (!ev || strcmp(ev, want_event)) { fprintf(stderr, "тап '%s': подія '%s', очікувалась '%s'\n", label, ev ? ev : "(нічого)", want_event); assert(0); }
  app_event(ev); rebuild();
}
static void tap_back(void) {
  const char *ev = mui_hit_test(e, 20, 28); assert(ev && !strcmp(ev, "назад")); app_event(ev); rebuild();
}

int main(void) {
  e = mui_create(measure, NULL);
  app_init(); rebuild();

  // --- головна: вкладки, значок, кнопки розділів
  assert(text("Галерея MavkaUI") && !text("‹"));                 // на головній немає стрілки
  assert(text("Віджети") && text("Про рушій") && text("20 ВІДЖЕТІВ"));
  assert(has_color(0xFFF3F5F9));                                 // панель вкладок

  // --- вкладка «Про рушій» і назад на «Віджети»
  tap_text("Про рушій", "вкладка1");
  assert(text("Прогрес, Вкладки, Перехід") && text("Роздільник, Перемикач, Прапорець"));
  tap_text("Віджети", "вкладка0");
  assert(text("Текст і кнопки"));

  // --- тема: темна й назад на світлу
  assert(has_color(0xFFFFFFFF) && !has_color(0xFF0F1623));
  tap_text("Темна тема", "тема");
  assert(has_color(0xFF0F1623) && has_color(0xFF0B2A5B));        // фон і AppBar темної палітри
  tap_text("Темна тема", "тема");
  assert(!has_color(0xFF0F1623));

  // --- Текст і кнопки
  tap_text("Текст і кнопки", "відкрити_текст");
  { const MuiCmd *small = text("Малий (12)"), *big = text("Жирний (22)"), *col = text("Кольоровий (#D81B60)");
    assert(small && big && col);
    assert(small->size == 12.f && big->size == 22.f && big->bold && !small->bold);
    assert(col->color == 0xFFD81B60); }
  assert(text("‹") && text("Текст і кнопки") && text("0"));
  tap_text("Додати +1", "плюс"); tap_text("Додати +1", "плюс");
  assert(text("2"));
  tap_back(); assert(text("Галерея MavkaUI"));

  // --- Розкладка
  tap_text("Розкладка: Колонка, Рядок", "відкрити_розкладка");
  assert(text("Рядок із Розтягнути:") && has_color(0xFFFFD700) && has_color(0xFFE8EEF7));
  tap_back();

  // --- Вибір і стан
  tap_text("Вибір і стан", "відкрити_вибір");
  assert(text("Гучність: 4 з 10") && has_color(0xFF0057B7));
  tap_text("Гучніше", "гучніше"); assert(text("Гучність: 5 з 10"));
  tap_text("Звук", "звук"); tap_text("Сповіщення", "сповіщення"); assert(text("✓"));
  tap_back();

  // --- Контейнери
  tap_text("Контейнери", "відкрити_контейнери");
  assert(text("Нижній шар, доволі широкий") && text("зверху") && text("Картка в Полях"));
  tap_back();

  // --- Введення
  tap_text("Введення тексту", "відкрити_введення");
  const MuiCmd *hint = text("Ваше ім'я"); assert(hint);
  const char *val = NULL; const char *fe = mui_hit_field(e, hint->x + 2, hint->y + 2, &val);
  assert(fe && !strcmp(fe, "ім'я"));
  app_event_text("ім'я", "Олег"); rebuild();
  assert(text("Привіт, Олег!"));
  tap_back();

  // --- Анімація переходів: вибір виду, вікно всередині сторінки, зворотний перехід
  tap_text("Анімація переходів", "відкрити_переходи");
  assert(text("Обраний вид: зсув") && text("Вікно") && text("1"));
  tap_text("карусель", "вид_карусель"); assert(text("Обраний вид: карусель"));
  tap_text("Перемкнути вікно", "вікно"); assert(text("2") && !text("1"));
  tap_back(); assert(text("Галерея MavkaUI") && !text("Обраний вид: карусель"));
  { mui_set_root(e, app_build()); mui_layout(e, 390, 844); }

  // --- Довгий список зі скролом
  tap_text("Довгий список", "відкрити_список");
  assert(text("Елемент 1") && !text("Елемент 40"));
  assert(mui_scroll(e, 200, 300, 1e6f)); mui_layout(e, 390, 844);
  assert(text("Елемент 40"));
  tap_back();
  assert(text("Галерея MavkaUI") && text("Віджети"));

  mui_destroy(e);
  puts("ГАЛЕРЕЯ: НАВІГАЦІЯ І ВСІ ВІДЖЕТИ: ТЕСТИ ПРОЙШЛИ");
  return 0;
}
