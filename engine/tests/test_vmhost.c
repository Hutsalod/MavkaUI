// Тест хоста Машини на справжній Машині: запуск, події, ввід у поле, помилка застосунку.
// Використання: test_vmhost <скрипт.м> calc|notes
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../vmhost.h"

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int frames, seen; static FILE *out;
static void notify(void *u) { (void)u; pthread_mutex_lock(&mu); frames++; pthread_cond_signal(&cv); pthread_mutex_unlock(&mu); }

static char *next_frame(void) {      // чекаємо новий кадр (до 10 с) і забираємо останній
  struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 10;
  pthread_mutex_lock(&mu);
  while (frames == seen) if (pthread_cond_timedwait(&cv, &mu, &ts)) { pthread_mutex_unlock(&mu); fprintf(out, "таймаут: кадру немає\n"); exit(1); }
  seen = frames; pthread_mutex_unlock(&mu);
  char *f = vmhost_take_frame(); assert(f); return f;
}
#define EXPECT(f, s) do { if (!strstr(f, s)) { fprintf(out, "очікували «%s» у кадрі:\n%s\n", s, f); exit(1); } } while (0)

int main(int argc, char **argv) {
  if (argc < 3) return 2;
  out = fdopen(dup(1), "w"); setvbuf(out, NULL, _IONBF, 0);   // власний вивід: stdout віддаємо Машині
  assert(vmhost_start(argv[1], notify, NULL) == 0);
  char *f = next_frame(); EXPECT(f, "екран"); free(f);
  if (!strcmp(argv[2], "calc")) {
    const char *ev[] = {"ц1", "ц2", "плюс", "ц3", "рівно"};
    for (int i = 0; i < 5; i++) { vmhost_send(ev[i]); free(next_frame()); }
    vmhost_send("діл"); free(next_frame()); vmhost_send("ц0"); free(next_frame());
    vmhost_send("рівно"); f = next_frame(); EXPECT(f, "Ділення на нуль"); free(f);
    vmhost_send("скинути"); f = next_frame(); EXPECT(f, "великий_текст 0"); free(f);
    vmhost_send("ц4"); free(next_frame()); vmhost_send("ц2"); f = next_frame(); EXPECT(f, "великий_текст 42"); free(f);
  } else {
    vmhost_send_text("ім'я", "Олег\nЛіна"); f = next_frame(); EXPECT(f, "Олег Ліна"); free(f);   // перенос рядка не ламає протокол
    vmhost_send("скинути"); f = next_frame(); free(f);
  }
  fprintf(out, "ХОСТ МАШИНИ (%s): ТЕСТИ ПРОЙШЛИ\n", argv[2]);
  _exit(0);
}
