// Хост Машини Мавки: запускає VM у фоновому потоці, пише події в її stdin і збирає кадри зі stdout.
// Платформно-незалежний (pthread + POSIX): Android і тести на десктопі. Рушія не чіпає: кадр передається
// текстом, а застосовує його (mui_set_tree) потік інтерфейсу.
#ifndef VMHOST_H
#define VMHOST_H
// Запустити застосунок (повний скрипт: widgets.mvk + застосунок). notify викликається з фонового потоку,
// коли з'явився новий кадр: у ньому лише сповістити потік UI, а кадр забрати через vmhost_take_frame.
int vmhost_start(const char *script_path, void (*notify)(void *), void *user);
void vmhost_send(const char *event);                          // звичайна подія
void vmhost_send_text(const char *event, const char *text);   // ввід у поле: "~~", подія, "=текст"
// Сервіси (інтернет і API пристрою). Машина друкує «@@тег|вид|поля…»; хост розбирає рядок і викликає handler
// з фонового потоку читання. Обробник виконує роботу (будь-який потік) і відповідає через vmhost_reply.
// fields: поля після виду, розділені '|', з екрануванням «\\» і «\p» (для '|'): розбирає vmhost_field.
typedef void (*vmhost_service_fn)(void *user, const char *tag, const char *kind, const char *fields);
void vmhost_set_service(vmhost_service_fn fn, void *user);
void vmhost_reply(const char *tag, const char *status, const char *body);   // відповідь застосунку (при_відповіді)
// n-те поле (з 0) без екранування; free. NULL, якщо поля немає.
char *vmhost_field(const char *fields, int n);
char *vmhost_take_frame(void);                                // останній кадр (free) або NULL
#endif
