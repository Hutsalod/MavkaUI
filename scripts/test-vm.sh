#!/bin/bash
# Порівнює режим VM (справжня Машина Мавки + widgets.mvk) зі скомпільованим режимом (mavkac):
# один і той самий приклад з однаковою послідовністю подій (engine/tests/vm/<приклад>.events)
# має дати однаковий підсумковий кадр. Потрібні cc, python3; Машина збирається scripts/build-vm.sh.
set -eo pipefail
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
[ -x build/vm/mavka ] || bash scripts/build-vm.sh
FLAGS="-Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -g -Iengine -Iengine/tests"
$CC $FLAGS engine/tests/vm_dump.c engine/mavkaui.c -o build/vm/vm_dump
fail=0
for ev in engine/tests/vm/*.events; do
  name="$(basename "$ev" .events)"
  src="examples/$name.м"
  python3 tools/mavkac.py "$src" -o "build/vm/$name.c" > /dev/null
  $CC $FLAGS -w engine/tests/native_dump.c "build/vm/$name.c" engine/mavkaui.c -o "build/vm/$name.native"
  "build/vm/$name.native" "$ev" > "build/vm/$name.native.txt"
  cat mavka-ui/widgets.mvk "$src" > "build/vm/$name.м"
  ./build/vm/mavka "build/vm/$name.м" < "$ev" 2>&1 | sed 's/\x1b\[[0-9;]*m//g' > "build/vm/$name.frames" || true
  if ! build/vm/vm_dump "build/vm/$name.frames" > "build/vm/$name.vm.txt" 2> "build/vm/$name.err"; then
    echo "✗ $name: VM не дала кадрів"; head -5 "build/vm/$name.frames"; fail=1; continue
  fi
  if diff -u "build/vm/$name.native.txt" "build/vm/$name.vm.txt" > "build/vm/$name.diff"; then echo "✓ $name"
  else echo "✗ $name: кадри VM і mavkac відрізняються (build/vm/$name.diff)"; head -12 "build/vm/$name.diff"; fail=1; fi
done
[ $fail = 0 ] && echo "VM ≡ mavkac: ВСІ ПРИКЛАДИ ЗБІГАЮТЬСЯ" || { echo "Є РОЗБІЖНОСТІ"; exit 1; }
