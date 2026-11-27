#!/bin/bash
# Збирає справжню Машину Мавки (ios/MavkaCore) у build/vm/mavka — лише потрібні cc і make-подібний паралелізм.
# Вихід: build/vm/mavka (виконуваний файл: ./build/vm/mavka файл.м). Повторний запуск лише донакопичує зміни.
set -eo pipefail
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
OUT="${OUT:-build/vm-$(uname -s)-$(uname -m)}"
[ -d ios/MavkaCore/src ] || { echo "Машини Мавки немає: завантажую з GitHub і перекладаю (Docker)..."; bash run.sh ios-export; }
mkdir -p "$OUT"
cat > "$OUT/main.c" <<'CEOF'
#include <string.h>
#include "mavka/main.h"
#include "mavka/prystriy.h"
int main(int argc, char **argv) {
  ю8 a[8]; int n = 0;
  for (int i = 0; i < argc && i < 8; i++) { a[n].розмір = strlen(argv[i]); a[n].дані = (п8 *)argv[i]; n++; }
  return (int)почати_мавку_ю8_ю8(n, a);
}
CEOF
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
export CC OUT
ls ios/MavkaCore/src/*.c ios/MavkaCore/host/*.c | xargs -n 1 -P "$JOBS" bash -c '
  f="$1"; o="$OUT/lib_$(echo "$f" | cksum | cut -d" " -f1).o"
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ]; then
    $CC -w -O0 -Iios/MavkaCore/include -Iios/MavkaCore -DMAVKA_VERSION="\"1.2.0\"" -c "$f" -o "$o" || { echo "ПОМИЛКА: $f"; exit 255; }
  fi' _
$CC -w -O0 -Iios/MavkaCore/include -Iios/MavkaCore -c "$OUT/main.c" -o "$OUT/main.o"
$CC -w -O0 -Iios/MavkaCore/include -Iios/MavkaCore -Iios/App -c ios/App/mavka_bridge.c -o "$OUT/bridge.o"
$CC "$OUT"/lib_*.o "$OUT/main.o" -lm -o "$OUT/mavka"
echo "Готово: $OUT/mavka"
