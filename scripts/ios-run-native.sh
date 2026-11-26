#!/bin/bash
# Компілює застосунок Мавки в C -> машинний код і запускає в iOS Simulator (без VM Мавки).
# Потрібні: Xcode, XcodeGen. Використання: ./scripts/ios-run-native.sh [examples/файл.м]
set -eo pipefail
cd "$(dirname "$0")/.."
command -v xcodegen >/dev/null || { echo "Встановіть XcodeGen: brew install xcodegen"; exit 1; }
python3 tools/mavkac.py "${1:-examples/галерея.м}" -o ios/Native/app.c
xcodegen generate --spec project-native.yml
UDID=$(bash scripts/pick-sim.sh)
echo "Симулятор: $UDID"
LOG=build/ios-native-build.log
if ! xcodebuild -project MavkaUINative.xcodeproj -scheme MavkaUINative -sdk iphonesimulator \
  -destination "platform=iOS Simulator,id=$UDID" -derivedDataPath build/ios-native build > "$LOG" 2>&1; then
  grep -E "error:" "$LOG" | sort -u | head -20
  echo "ЗБІРКА НЕ ВДАЛАСЬ (повний лог: $LOG). Стару версію не встановлюю."
  exit 1
fi
echo "Збірка успішна"
# 1) завантажити пристрій (помилки показуємо)
xcrun simctl boot "$UDID" 2>&1 | grep -v "current state: Booted" || true
# 2) відкрити вікно Simulator: шукаємо всередині Xcode, бо розташування залежить від версії
XCODE_APP="$(dirname "$(dirname "$(xcode-select -p)")")"
SIMAPP=$(find "$XCODE_APP" -maxdepth 5 -name Simulator.app 2>/dev/null | head -1)
[ -z "$SIMAPP" ] && SIMAPP=$(mdfind "kMDItemFSName == 'Simulator.app'" 2>/dev/null | head -1)
if [ -n "$SIMAPP" ]; then open "$SIMAPP"; else echo "Simulator.app не знайдено — відкриваю проєкт у Xcode: натисніть Run (▶), Xcode сам запустить симулятор."; open MavkaUINative.xcodeproj; fi
xcrun simctl bootstatus "$UDID" -b
APP=$(find build/ios-native -name "MavkaUINative.app" -path "*iphonesimulator*" | head -1)
xcrun simctl install "$UDID" "$APP"
xcrun simctl launch "$UDID" studio.hutsalod.mavkauinative
