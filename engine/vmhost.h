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
char *vmhost_take_frame(void);                                // останній кадр (free) або NULL
#endif
