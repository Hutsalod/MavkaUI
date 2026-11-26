#!/bin/bash
# Android: Мавка -> C (mavkac) -> NDK (рушій + застосунок) -> APK. Потрібні Android Studio (SDK+NDK) і gradle.
set -e
cd "$(dirname "$0")/.."
python3 tools/mavkac.py "${1:-examples/галерея.м}" -o android/app/src/main/cpp/app.c
cd android
if [ ! -x ./gradlew ]; then
  command -v gradle >/dev/null || { echo "Встановіть gradle: brew install gradle (або відкрийте папку android у Android Studio)"; exit 1; }
  gradle wrapper --gradle-version 8.7
fi
./gradlew installDebug
adb shell am start -n studio.hutsalod.mavkaui/.MainActivity
