// JNI-міст: Kotlin-в'ю <-> C-рушій. Платформа лише вимірює текст і малює display list.
#include <jni.h>
#include <stdlib.h>
#include "app_api.h"
#include "mavkaui.h"

static JavaVM *g_vm;
static jobject g_view;          // глобальне посилання на MuiView
static jmethodID g_measure;     // float[] measure(String, float, boolean)
static MuiEngine *g_engine;

static void measure_cb(const char *text, float size, int bold, float *w, float *h, void *user) {
  (void)user;
  JNIEnv *env; (*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6);
  jstring s = (*env)->NewStringUTF(env, text);
  jfloatArray r = (jfloatArray)(*env)->CallObjectMethod(env, g_view, g_measure, s, size, (jboolean)(bold != 0));
  float v[2]; (*env)->GetFloatArrayRegion(env, r, 0, 2, v);
  *w = v[0]; *h = v[1];
  (*env)->DeleteLocalRef(env, s); (*env)->DeleteLocalRef(env, r);
}

JNIEXPORT void JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeInit(JNIEnv *env, jobject self) {
  (*env)->GetJavaVM(env, &g_vm);
  g_view = (*env)->NewGlobalRef(env, self);
  jclass c = (*env)->GetObjectClass(env, self);
  g_measure = (*env)->GetMethodID(env, c, "measure", "(Ljava/lang/String;FZ)[F");
  g_engine = mui_create(measure_cb, NULL);
  app_init();
  mui_set_root(g_engine, app_build());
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
  app_event(ev);
  mui_set_root(g_engine, app_build());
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
  app_event_text(e, t);
  mui_set_root(g_engine, app_build());
  (*env)->ReleaseStringUTFChars(env, ev, e); (*env)->ReleaseStringUTFChars(env, text, t);
}

// Анімації: dt у мс; true — ще є що анімувати (треба перемалювати й викликати знову на наступному кадрі).
JNIEXPORT jboolean JNICALL Java_studio_hutsalod_mavkaui_MuiView_nativeTick(JNIEnv *env, jobject self, jfloat dt) {
  (void)env; (void)self; return mui_tick(g_engine, dt) != 0;
}
