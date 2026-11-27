#!/bin/bash
# Android. Використання: ./scripts/android-run.sh [examples/файл.м] [vm|native]
#   vm (типово):  справжня Машина Мавки виконує застосунок, рушій малює її дерево (див. docs/BUILD.md);
#   native:       запасний шлях, mavkac перекладає Мавку в C і NDK збирає все разом.
# Потрібні Android Studio (SDK + NDK), gradle; для режиму vm ще Docker (раз: завантаження Машини з GitHub).
set -e
cd "$(dirname "$0")/.."
APP="${1:-examples/галерея.м}"; MODE="${2:-vm}"
ASSET=android/app/src/main/assets/app.mvk
if [ "$MODE" = "vm" ]; then
  [ -d ios/MavkaCore/src ] || { echo "Машини Мавки немає: завантажую з GitHub і перекладаю (Docker)..."; bash run.sh ios-export; }
  mkdir -p "$(dirname "$ASSET")"
  cat mavka-ui/widgets.mvk "$APP" > "$ASSET"
  GRADLE_ARGS="-PmavkaVm=true"
elif [ "$MODE" = "native" ]; then
  rm -f "$ASSET"
  python3 tools/mavkac.py "$APP" -o android/app/src/main/cpp/app.c
  GRADLE_ARGS=""
else
  echo "Невідомий режим '$MODE': vm або native"; exit 1
fi
cd android
if [ ! -x ./gradlew ]; then
  command -v gradle >/dev/null || { echo "Встановіть gradle: brew install gradle (або відкрийте папку android у Android Studio)"; exit 1; }
  gradle wrapper --gradle-version 8.7
fi
./gradlew $GRADLE_ARGS installDebug
adb shell am start -n studio.hutsalod.mavkaui/.MainActivity
