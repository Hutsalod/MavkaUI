// Тест Дієкоду: таблиця, escape, довжина, зворотне перетворення.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dyiekod.h"

static void check(const char *u, const unsigned char *want, size_t wn) {
  size_t n; unsigned char *k = dk_from_utf8(u, &n);
  assert(k && n == wn && !memcmp(k, want, wn));
  char *back = dk_to_utf8(k, n); assert(!strcmp(back, u)); free(back); free(k);
}
int main(void) {
  // «Привіт» — по одному байту на літеру: П=46 р=79 и=70 в=83 і=71 т=81 (таблиця з КД.в.ц)
  { const unsigned char w[] = {46, 79, 70, 83, 71, 81}; check("Привіт", w, sizeof w); }
  // розділові знаки й службові: кома=107, пропуск=126, оклик=112, міжряд=127 ('\n')
  { const unsigned char w[] = {107, 126, 112, 127}; check(",\x20!\n", w, sizeof w); }
  // апостроф ʼ (U+02BC)=106, звичайний ' (U+0027)=114
  { const unsigned char w[] = {106, 114}; check("\xCA\xBC'", w, sizeof w); }
  // літери, яких немає в Дієкоді (латиниця, ✓): escape 1, 94 + 4 шестибітні байти
  { const unsigned char w[] = {1, 94, 32 + 0, 32 + 0, 32 + 1, 32 + 1};   // 'A' = 65 = 1<<6 | 1
    check("A", w, sizeof w); }
  { size_t n; unsigned char *k = dk_from_utf8("\xE2\x9C\x93", &n);   // ✓ U+2713 = 10003
    assert(n == 6 && k[0] == 1 && k[1] == 94);
    uint32_t cp; assert(dk_6bit(k + 2, &cp) && cp == 0x2713); free(k); }
  // CR на вході пропускається
  { size_t n; unsigned char *k = dk_from_utf8("П\r\n", &n); assert(n == 2 && k[0] == 46 && k[1] == 127); free(k); }
  assert(dk_length("Мавка") == 5 && dk_length("Hi") == 12 && dk_length("") == 0);
  // зріз посеред escape не ламає перетворення назад
  { size_t n; unsigned char *k = dk_from_utf8("A", &n); char *u = dk_to_utf8(k, 3); assert(!strcmp(u, "\xEF\xBF\xBD")); free(u); free(k); }
  // сирий фрагмент UTF-8 (1, 62, довжина, байти) читається
  { const unsigned char raw[] = {1, 62, 32, 32, 32, 32 + 2, 0xD0, 0x96}; char *u = dk_to_utf8(raw, sizeof raw); assert(!strcmp(u, "\xD0\x96")); free(u); }
  puts("ДІЄКОД: ТЕСТИ ПРОЙШЛИ");
  return 0;
}
