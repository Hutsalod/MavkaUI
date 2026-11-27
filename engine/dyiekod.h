// Дієкод для скомпільованих застосунків MavkaUI (header-only).
//
// У справжній Машині Мавки тексти зберігаються не в Unicode, а в Дієкоді: один байт 0..127 на символ
// (українські літери, цифри, розділові знаки), решта Unicode кодується escape-послідовністю.
// Джерело: github.com/mavka-ukr/mavka, машина/КД/визначення/КД/КД.в.ц і машина/КД/КД.ц.
//
// Тут тексти застосунку лишаються UTF-8 (так їх малює рендерер), а Дієкод використовується для
// семантики текстових операцій (довжина, індекс, зріз) — вона збігається з Машиною Мавки.
//
//   Дієкод             UTF-8
//   байт 0..127        літера/знак за таблицею DK_TO_U (126 = пропуск, 127 = міжряд = '\n')
//   1, 94, b0 b1 b2 b3 один символ Unicode з кодом (b0-32)<<18 | (b1-32)<<12 | (b2-32)<<6 | (b3-32)
//   1, 62, b0..b3, ... фрагмент сирих UTF-8 байтів: довжина в 4 шестибітних байтах, далі самі байти
//   13 (CR) на вході пропускається
#ifndef MAVKA_DYIEKOD_H
#define MAVKA_DYIEKOD_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DK_NONE 0xFFFFu
// Код Дієкоду -> код Unicode (DK_NONE: не визначено).
static const uint16_t DK_TO_U[128] = {
  0x0000, 0x0001, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x0025,
  0x0024, 0x0023, 0x0040, 0x005C, 0x005F, 0x005E, 0x007E, 0x003D,
  0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
  0x0038, 0x0039, 0x002B, 0x002D, 0x002A, 0x002F, 0x0026, 0x007C,
  0x0410, 0x0411, 0x0413, 0x0414, 0x0415, 0x0417, 0x0418, 0x0406,
  0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F, 0x0420,
  0x0421, 0x0422, 0x0423, 0x0412, 0x0424, 0x0425, 0x0428, 0x0416,
  0x0426, 0x0427, 0x0429, 0x042F, 0x0404, 0x0407, 0x042E, 0x042C,
  0x0430, 0x0431, 0x0433, 0x0434, 0x0435, 0x0437, 0x0438, 0x0456,
  0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F, 0x0440,
  0x0441, 0x0442, 0x0443, 0x0432, 0x0444, 0x0445, 0x0448, 0x0436,
  0x0446, 0x0447, 0x0449, 0x044F, 0x0454, 0x0457, 0x044E, 0x044C,
  0x0490, 0xFFFF, 0xFFFF, 0xFFFF, 0x042A, 0x0491, 0xFFFF, 0xFFFF,
  0xFFFF, 0x044A, 0x02BC, 0x002C, 0x003A, 0x003B, 0x002E, 0x003F,
  0x0021, 0x0022, 0x0027, 0x0060, 0x005B, 0x005D, 0x0028, 0x0029,
  0x007B, 0x007D, 0x003C, 0x003E, 0xFFFF, 0xFFFF, 0x0020, 0x000A,
};

static int dk_from_u(uint32_t cp) {   // код Unicode -> код Дієкоду або -1
  if (cp == DK_NONE) return -1;
  for (int i = 0; i < 128; i++) if (DK_TO_U[i] == cp) return i;
  return -1;
}

// Розбір одного символа UTF-8: повертає довжину в байтах (0 — помилка), код у *cp.
static int dk_utf8_next(const unsigned char *s, uint32_t *cp) {
  if (s[0] < 0x80) { *cp = s[0]; return 1; }
  if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *cp = ((uint32_t)(s[0] & 31) << 6) | (s[1] & 63); return 2; }
  if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
    *cp = ((uint32_t)(s[0] & 15) << 12) | ((uint32_t)(s[1] & 63) << 6) | (s[2] & 63); return 3; }
  if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
    *cp = ((uint32_t)(s[0] & 7) << 18) | ((uint32_t)(s[1] & 63) << 12) | ((uint32_t)(s[2] & 63) << 6) | (s[3] & 63); return 4; }
  return 0;
}
static int dk_utf8_put(uint32_t cp, char *o) {
  if (cp < 0x80) { o[0] = (char)cp; return 1; }
  if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 63)); return 2; }
  if (cp < 0x10000) { o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
  o[0] = (char)(0xF0 | (cp >> 18)); o[1] = (char)(0x80 | ((cp >> 12) & 63)); o[2] = (char)(0x80 | ((cp >> 6) & 63)); o[3] = (char)(0x80 | (cp & 63)); return 4;
}

// UTF-8 -> Дієкод. Повертає буфер (malloc, без кінцевого нуля) і довжину в *n; NULL — некоректний UTF-8
// або код вище 16777215 (тоді *n = позиція помилки).
static unsigned char *dk_from_utf8(const char *u, size_t *n) {
  size_t ul = strlen(u), o = 0;
  unsigned char *out = malloc(ul * 6 + 1);
  const unsigned char *s = (const unsigned char *)u;
  for (size_t i = 0; i < ul;) {
    if (s[i] == 13) { i++; continue; }
    uint32_t cp; int l = dk_utf8_next(s + i, &cp);
    if (!l || cp > 16777215u) { free(out); if (n) *n = i; return NULL; }
    int k = dk_from_u(cp);
    if (k >= 0) out[o++] = (unsigned char)k;
    else {
      out[o++] = 1; out[o++] = 94;
      out[o++] = (unsigned char)(((cp >> 18) & 63) + 32); out[o++] = (unsigned char)(((cp >> 12) & 63) + 32);
      out[o++] = (unsigned char)(((cp >> 6) & 63) + 32);  out[o++] = (unsigned char)((cp & 63) + 32);
    }
    i += (size_t)l;
  }
  if (n) *n = o;
  return out;
}

// Скільки байтів займе текст у Дієкоді — це і є «довжина» тексту в Машині Мавки.
static size_t dk_length(const char *u) {
  size_t n = 0; unsigned char *k = dk_from_utf8(u, &n);
  if (!k) return 0;
  free(k); return n;
}

static int dk_6bit(const unsigned char *b, uint32_t *v) {
  uint32_t r = 0;
  for (int i = 0; i < 4; i++) { if (b[i] < 32 || b[i] > 95) return 0; r = (r << 6) | (uint32_t)(b[i] - 32); }
  *v = r; return 1;
}

// Дієкод -> UTF-8 (malloc, з кінцевим нулем). Терпимий до обрізаних послідовностей (після зрізу в
// середині escape): некоректне місце стає U+FFFD.
static char *dk_to_utf8(const unsigned char *k, size_t n) {
  char *out = malloc(n * 4 + 8); size_t o = 0;
  for (size_t i = 0; i < n;) {
    unsigned char b = k[i];
    if (b == 1) {
      if (i + 1 < n && k[i + 1] == 94 && i + 5 < n) {
        uint32_t cp;
        if (dk_6bit(k + i + 2, &cp) && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF)) o += (size_t)dk_utf8_put(cp, out + o);
        else o += (size_t)dk_utf8_put(0xFFFD, out + o);
        i += 6; continue;
      }
      if (i + 1 < n && k[i + 1] == 62 && i + 5 < n) {      // фрагмент сирих UTF-8 байтів
        uint32_t len;
        if (dk_6bit(k + i + 2, &len) && i + 6 + len <= n) { memcpy(out + o, k + i + 6, len); o += len; i += 6 + len; continue; }
      }
      int cut = i + 1 < n && (k[i + 1] == 94 || k[i + 1] == 62);   // обрізана послідовність: решта — одна помилка
      o += (size_t)dk_utf8_put(0xFFFD, out + o); i = cut || i + 2 > n ? n : i + 2; continue;   // або інша вказівка
    }
    uint16_t u = DK_TO_U[b & 127];
    o += (size_t)dk_utf8_put(u == DK_NONE || b > 127 ? 0xFFFD : u, out + o);
    i++;
  }
  out[o] = 0; return out;
}

#endif
