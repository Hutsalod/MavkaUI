// Інтерфейс скомпільованого застосунку (реалізує згенерований mavkac C-файл).
#ifndef APP_API_H
#define APP_API_H
#include "mavkaui.h"
void app_init(void);               // створити об'єкт застосунку
void app_event(const char *event); // обробити подію (при_події)
void app_event_text(const char *event, const char *text); // ввід у поле (при_тексті)
MuiNode *app_build(void);          // побудувати дерево (будувати); передати в mui_set_root
#endif
