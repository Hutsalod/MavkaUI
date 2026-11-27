#!/bin/bash
# Порівнює режим VM (справжня Машина Мавки + widgets.mvk) зі скомпільованим режимом (mavkac):
# один і той самий приклад з однаковою послідовністю подій (engine/tests/vm/<приклад>.events)
# має дати однаковий підсумковий кадр. Потрібні cc, python3; Машина збирається scripts/build-vm.sh.
set -eo pipefail
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
OUT="${OUT:-build/vm-$(uname -s)-$(uname -m)}"
[ -x $OUT/mavka -a -f $OUT/bridge.o ] || OUT="$OUT" bash scripts/build-vm.sh
FLAGS="-Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -g -Iengine -Iengine/tests"
$CC $FLAGS engine/tests/vm_dump.c engine/mavkaui.c -o $OUT/vm_dump
# хост Машини (його ж використовує Android): запуск, події, ввід у поле, на справжній Машині
$CC -w -g -Iengine -Iios/MavkaCore -Iios/App engine/tests/test_vmhost.c engine/vmhost.c "$OUT/bridge.o" "$OUT"/lib_*.o -lm -lpthread -o "$OUT/test_vmhost"
fail=0
for pair in "калькулятор:calc" "нотатки:notes" "погода:net"; do
  cat mavka-ui/widgets.mvk "examples/${pair%%:*}.м" > "$OUT/host_${pair##*:}.м"
  timeout 60 "$OUT/test_vmhost" "$OUT/host_${pair##*:}.м" "${pair##*:}" || { echo "✗ хост Машини (${pair##*:})"; fail=1; }
done
for ev in engine/tests/vm/*.events; do
  name="$(basename "$ev" .events)"
  src="examples/$name.м"
  python3 tools/mavkac.py "$src" -o "$OUT/$name.c" > /dev/null
  $CC $FLAGS -w engine/tests/native_dump.c "$OUT/$name.c" engine/mavkaui.c -o "$OUT/$name.native"
  "$OUT/$name.native" "$ev" > "$OUT/$name.native.txt"
  cat mavka-ui/widgets.mvk "$src" > "$OUT/$name.м"
  $OUT/mavka "$OUT/$name.м" < "$ev" 2>&1 | sed 's/\x1b\[[0-9;]*m//g' > "$OUT/$name.frames" || true
  if ! $OUT/vm_dump "$OUT/$name.frames" > "$OUT/$name.vm.txt" 2> "$OUT/$name.err"; then
    echo "✗ $name: VM не дала кадрів"; head -5 "$OUT/$name.frames"; fail=1; continue
  fi
  if diff -u "$OUT/$name.native.txt" "$OUT/$name.vm.txt" > "$OUT/$name.diff"; then echo "✓ $name"
  else echo "✗ $name: кадри VM і mavkac відрізняються ($OUT/$name.diff)"; head -12 "$OUT/$name.diff"; fail=1; fi
done
[ $fail = 0 ] && echo "VM ≡ mavkac: ВСІ ПРИКЛАДИ ЗБІГАЮТЬСЯ" || { echo "Є РОЗБІЖНОСТІ"; exit 1; }
