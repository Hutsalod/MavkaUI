// JNI-міст: Kotlin-в'ю <-> C-рушій. Платформа лише вимірює текст і малює display list.
#include <jni.h>
#include <stdlib.h>
#include "mavkaui.h"
#ifdef MAVKA_VM
#include "vmhost.h"      // режим VM: справжня Машина Мавки виконує застосунок, рушій малює її дерево
#else
#include "app_api.h"     // нативний режим: застосунок скомпільований mavkac
#endif

static JavaVM *g_vm;
static jobject g_view;          // глобальне посилання на MuiView
static jmethodID g_measure;     // float[] measure(String, float, boolean)
static MuiEngine *g_engine;
static jmethodID g_on_frame, g_on_service;    // void onVmFrame(): викликається з потоку Машини, коли готовий новий кадр

static void measure_cb(const char *text, float size, int bold, float *w, float *h, void *user) {
  (void)user;
  JNIEnv *env; (*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6);
  jstring s = (*env)->NewStringUTF(env, text);
  jfloatArray r = (jfloatArray)(*env)->CallObjectMethod(env, g_view, g_measure, s, size, (jboolean)(bold != 0));
  float v[2]; (*env)->GetFloatArrayRegion(env, r, 0, 2, v);
  *w = v[0]; *h = v[1];
  (*env)->DeleteLocalRef(env, s); (*env)->DeleteLocalRef(env, r);
}

#ifdef MAVKA_VM
static void vm_notify(void *user) {
  (void)user; JNIEnv *env; int attached = 0;
  if ((*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) {
    if ((*g_vm)->AttachCurrentThread(g_vm, &env, NULL) != JNI_OK) return;
    attached = 1;
  }
  (*env)->CallVoidMethod(env, g_view, g_on_frame);
  (void)attached;      // потік Машини живе весь час роботи застосунку: від'єднувати не треба
}

// Запит сервісу від застосунку (потік читання Машини): передаємо Kotlin-сервісам, відповідь — nativeReply.
static void vm_service(void *user, const char *tag, const char *kind, const char *fields) {
  (void)user; JNIEnv *env;
  if ((*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK && (*g_vm)->AttachCurrentThread(g_vm, &env, NULL) != JNI_OK) return;
  jstring t = (*env)->NewStringUTF(env, tag), k = (*env)->NewStringUTF(env, kind), f = (*env)->NewStringUTF(env, fields);
  (*env)->CallVoidMethod(env, g_view, g_on_service, t, k, f);
  if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
  (*env)->DeleteLocalRef(env, t); (*env)->DeleteLocalRef(env, k); (*env)->DeleteLocalRef(env, f);
}
#endif

JNIEXPORT void JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeInit(JNIEnv *env, jobject self, jstring script) {
  (*env)->GetJavaVM(env, &g_vm);
  g_view = (*env)->NewGlobalRef(env, self);
  jclass c = (*env)->GetObjectClass(env, self);
  g_measure = (*env)->GetMethodID(env, c, "measure", "(Ljava/lang/String;FZ)[F");
  g_on_frame = (*env)->GetMethodID(env, c, "onVmFrame", "()V");
  g_engine = mui_create(measure_cb, NULL);
#ifdef MAVKA_VM
  g_on_service = (*env)->GetMethodID(env, c, "onVmService", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V");
  vmhost_set_service(vm_service, NULL);
  const char *path = (*env)->GetStringUTFChars(env, script, NULL);
  vmhost_start(path, vm_notify, NULL);
  (*env)->ReleaseStringUTFChars(env, script, path);
#else
  (void)script;
  app_init();
  mui_set_root(g_engine, app_build());
#endif
}

// Режим VM: забрати останній кадр Машини й застосувати його (викликається з потоку інтерфейсу). true — кадр був.
JNIEXPORT jboolean JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeApplyFrame(JNIEnv *env, jobject self) {
  (void)env; (void)self;
#ifdef MAVKA_VM
  char *f = vmhost_take_frame();
  if (!f) return JNI_FALSE;
  mui_set_tree(g_engine, f); free(f);
  return JNI_TRUE;
#else
  return JNI_FALSE;
#endif
}

// Відповідь сервісу застосунку (будь-який потік): статус і тіло йдуть у при_відповіді.
JNIEXPORT void JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeReply(JNIEnv *env, jobject self, jstring tag, jstring status, jstring body) {
  (void)self;
  const char *t = (*env)->GetStringUTFChars(env, tag, NULL), *s = (*env)->GetStringUTFChars(env, status, NULL), *b = (*env)->GetStringUTFChars(env, body, NULL);
#ifdef MAVKA_VM
  vmhost_reply(t, s, b);
#endif
  (*env)->ReleaseStringUTFChars(env, tag, t); (*env)->ReleaseStringUTFChars(env, status, s); (*env)->ReleaseStringUTFChars(env, body, b);
}

JNIEXPORT void JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeLayout(JNIEnv *env, jobject self, jfloat w, jfloat h) {
  (void)env; (void)self; mui_layout(g_engine, w, h);
}

// Команди малювання: по 9 float на команду [type,x,y,w,h,color,radius,size,bold]; тексти — окремим масивом.
JNIEXPORT jfloatArray JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeCommands(JNIEnv *env, jobject self) {
  (void)self; size_t n; const MuiCmd *c = mui_display_list(g_engine, &n);
  jfloatArray out = (*env)->NewFloatArray(env, (jsize)(n * 9));
  float *buf = malloc(sizeof(float) * (n ? n : 1) * 9);
  for (size_t i = 0; i < n; i++) {
    float *p = buf + i * 9;
    p[0] = (float)c[i].type; p[1] = c[i].x; p[2] = c[i].y; p[3] = c[i].w; p[4] = c[i].h;
    p[5] = (float)(int)c[i].color; p[6] = c[i].radius; p[7] = c[i].size; p[8] = (float)c[i].bold;
  }
  (*env)->SetFloatArrayRegion(env, out, 0, (jsize)(n * 9), buf);
  free(buf);
  return out;
}

JNIEXPORT jobjectArray JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeTexts(JNIEnv *env, jobject self) {
  (void)self; size_t n; const MuiCmd *c = mui_display_list(g_engine, &n);
  jobjectArray out = (*env)->NewObjectArray(env, (jsize)n, (*env)->FindClass(env, "java/lang/String"), NULL);
  for (size_t i = 0; i < n; i++) if (c[i].type == MUI_TEXT && c[i].text) {
    jstring s = (*env)->NewStringUTF(env, c[i].text);
    (*env)->SetObjectArrayElement(env, out, (jsize)i, s); (*env)->DeleteLocalRef(env, s);
  }
  return out;
}

JNIEXPORT jboolean JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeScroll(JNIEnv *env, jobject self, jfloat x, jfloat y, jfloat dy) {
  (void)env; (void)self; return mui_scroll(g_engine, x, y, dy) != 0;
}

// Тап: hit-test -> подія застосунку -> нове дерево. 1, якщо подію оброблено.
JNIEXPORT jboolean JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeTap(JNIEnv *env, jobject self, jfloat x, jfloat y) {
  (void)env; (void)self;
  const char *ev = mui_hit_test(g_engine, x, y);
  if (!ev) return JNI_FALSE;
#ifdef MAVKA_VM
  vmhost_send(ev);       // кадр прийде з потоку Машини: onVmFrame
#else
  app_event(ev);
  mui_set_root(g_engine, app_build());
#endif
  return JNI_TRUE;
}

// Поле під точкою: [подія, значення] або null.
JNIEXPORT jobjectArray JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeHitField(JNIEnv *env, jobject self, jfloat x, jfloat y) {
  (void)self; const char *val = ""; const char *ev = mui_hit_field(g_engine, x, y, &val);
  if (!ev) return NULL;
  jobjectArray out = (*env)->NewObjectArray(env, 2, (*env)->FindClass(env, "java/lang/String"), NULL);
  (*env)->SetObjectArrayElement(env, out, 0, (*env)->NewStringUTF(env, ev));
  (*env)->SetObjectArrayElement(env, out, 1, (*env)->NewStringUTF(env, val));
  return out;
}

JNIEXPORT void JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeText(JNIEnv *env, jobject self, jstring ev, jstring text) {
  (void)self;
  const char *e = (*env)->GetStringUTFChars(env, ev, NULL), *t = (*env)->GetStringUTFChars(env, text, NULL);
#ifdef MAVKA_VM
  vmhost_send_text(e, t);
#else
  app_event_text(e, t);
  mui_set_root(g_engine, app_build());
#endif
  (*env)->ReleaseStringUTFChars(env, ev, e); (*env)->ReleaseStringUTFChars(env, text, t);
}

// Анімації: dt у мс; true — ще є що анімувати (треба перемалювати й викликати знову на наступному кадрі).
JNIEXPORT jboolean JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeTick(JNIEnv *env, jobject self, jfloat dt) {
  (void)env; (void)self; return mui_tick(g_engine, dt) != 0;
}
