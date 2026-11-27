#!/bin/bash
# Усі тести без Docker/Xcode/Android: потрібні лише cc (gcc або clang) і python3.
#   1) тести рушія (layout, reconcile, scroll, flex, перенос тексту, поле, стек...)
#   2) компілятор mavkac: кожен приклад компілюється в C і проганяється з рушієм
# Обидва етапи — під AddressSanitizer + UndefinedBehaviorSanitizer.
set -eo pipefail
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
mkdir -p build
echo "== тести рушія =="
$CC -Wall -Wextra -fsanitize=address,undefined -g -Iengine \
  engine/tests/test_engine.c engine/mavkaui.c -o build/test_engine
build/test_engine | grep -E "ТЕСТИ|ПРОЙШЛИ"
echo "== Дієкод =="
$CC -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -g -Iengine \
  engine/tests/test_dyiekod.c -o build/test_dyiekod
build/test_dyiekod
echo "== компілятор і приклади =="
bash scripts/test-compiler.sh 2>&1 | grep -E "ТЕСТИ|ПРОЙШЛИ|error|Assertion|Помилка"
echo "ВСЕ ГАРАЗД"
