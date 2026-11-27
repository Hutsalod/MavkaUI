#include "vmhost.h"
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern int mavka_run_file(const char *path);   // ios/App/mavka_bridge.c

static int g_ev_fd = -1;
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static char *g_frame;
static void (*g_notify)(void *);
static void *g_user;
static const char *MARK = "кінець_кадру";
static const char *EXIT_MARK = "\x01кінець_мавки";

typedef struct { char *p; size_t n, cap; } Buf;
static void buf_add(Buf *b, const char *s, size_t n) {
  if (b->n + n + 1 > b->cap) { b->cap = (b->n + n + 1) * 2; b->p = realloc(b->p, b->cap); }
  memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}

static void publish(char *frame) {
  pthread_mutex_lock(&g_mu); free(g_frame); g_frame = frame; pthread_mutex_unlock(&g_mu);
  if (g_notify) g_notify(g_user);
}

// прибрати ANSI-послідовності й \r з рядка (Машина фарбує повідомлення про помилки)
static size_t clean(char *s, size_t n) {
  size_t o = 0;
  for (size_t i = 0; i < n; i++) {
    if (s[i] == '\r') continue;
    if (s[i] == 0x1b && i + 1 < n && s[i + 1] == '[') { i += 2; while (i < n && !((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= 'a' && s[i] <= 'z'))) i++; continue; }
    s[o++] = s[i];
  }
  s[o] = 0; return o;
}

// Помилка Машини: показуємо її в самому застосунку (рядки виводу від останнього кадру)
static char *error_tree(const char *raw) {
  Buf b = {0}; const char *head = "екран Помилка\n  прокрутка\n    текст Мавка завершилась\n";
  buf_add(&b, head, strlen(head));
  int lines = 0;
  for (const char *p = raw; *p && lines < 60; lines++) {
    const char *nl = strchr(p, '\n'); size_t len = nl ? (size_t)(nl - p) : strlen(p);
    buf_add(&b, "    текст ", 11); buf_add(&b, p, len); buf_add(&b, "\n", 1);
    p = nl ? nl + 1 : p + len;
  }
  return b.p;
}

static void *reader(void *arg) {
  int fd = (int)(long)arg; char chunk[4096];
  Buf line = {0}, frame = {0};
  buf_add(&line, "", 0); buf_add(&frame, "", 0);
  for (;;) {
    ssize_t n = read(fd, chunk, sizeof chunk);
    if (n <= 0) break;
    for (ssize_t i = 0; i < n; i++) {
      if (chunk[i] != '\n') { buf_add(&line, &chunk[i], 1); continue; }
      size_t len = clean(line.p, line.n); line.n = 0;
      char *t = line.p; while (*t == ' ') t++;
      if (!strcmp(t, MARK)) { publish(strdup(frame.p)); frame.n = 0; frame.p[0] = 0; }
      else if (!strncmp(line.p, EXIT_MARK, strlen(EXIT_MARK))) { publish(error_tree(frame.p)); return NULL; }
      else { buf_add(&frame, line.p, len); buf_add(&frame, "\n", 1); }
      line.p[0] = 0;
    }
  }
  return NULL;
}

static void *vm_thread(void *arg) {
  char *path = arg; int code = mavka_run_file(path);
  char msg[64]; int l = snprintf(msg, sizeof msg, "\n%s %d\n", EXIT_MARK, code);
  (void)!write(1, msg, (size_t)l);
  return NULL;
}

int vmhost_start(const char *script_path, void (*notify)(void *), void *user) {
  int in[2], out[2];
  if (pipe(in) || pipe(out)) return -1;
  signal(SIGPIPE, SIG_IGN);
  g_notify = notify; g_user = user;
  dup2(in[0], 0); close(in[0]);
  dup2(out[1], 1); dup2(out[1], 2); close(out[1]);
  setvbuf(stdout, NULL, _IONBF, 0);
  g_ev_fd = in[1];
  pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 16u << 20);   // Машина рекурсивна
  pthread_t t1, t2;
  if (pthread_create(&t2, NULL, reader, (void *)(long)out[0])) return -1;
  if (pthread_create(&t1, &a, vm_thread, strdup(script_path))) return -1;
  pthread_detach(t1); pthread_detach(t2);
  return 0;
}

static void write_line(const char *s) { if (g_ev_fd >= 0) (void)!write(g_ev_fd, s, strlen(s)); }
static char *oneline(const char *s) { char *c = strdup(s ? s : ""); for (char *p = c; *p; p++) if (*p == '\n' || *p == '\r') *p = ' '; return c; }

void vmhost_send(const char *event) {
  char *e = oneline(event); size_t n = strlen(e);
  char *m = malloc(n + 2); memcpy(m, e, n); m[n] = '\n'; m[n + 1] = 0;
  write_line(m); free(m); free(e);
}
void vmhost_send_text(const char *event, const char *text) {
  char *e = oneline(event), *t = oneline(text);
  size_t n = strlen(e) + strlen(t) + 8; char *m = malloc(n);
  snprintf(m, n, "~~\n%s\n=%s\n", e, t);
  write_line(m); free(m); free(e); free(t);
}
char *vmhost_take_frame(void) {
  pthread_mutex_lock(&g_mu); char *f = g_frame; g_frame = NULL; pthread_mutex_unlock(&g_mu); return f;
}
