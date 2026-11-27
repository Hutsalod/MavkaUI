#!/bin/bash
# Збирає й запускає MavkaUI в iOS Simulator. Потрібні: Xcode, XcodeGen (brew install xcodegen).
set -e
cd "$(dirname "$0")/.."
command -v xcodegen >/dev/null || { echo "Встановіть XcodeGen: brew install xcodegen"; exit 1; }
[ -d ios/MavkaCore/src ] || { echo "Машини Мавки немає: завантажую з GitHub і перекладаю (Docker)..."; bash run.sh ios-export; }
cp "${1:-examples/лічильник.м}" ios/App/Resources/counter.mvk   # застосунок: ./scripts/ios-run.sh examples/калькулятор.м
cp mavka-ui/widgets.mvk ios/App/Resources/widgets.mvk
xcodegen generate
UDID=$(bash scripts/pick-sim.sh)
echo "Симулятор: $UDID"
xcodebuild -project MavkaUI.xcodeproj -scheme MavkaUI -sdk iphonesimulator \
  -destination "platform=iOS Simulator,id=$UDID" -derivedDataPath build/ios build | tail -25
# 1) завантажити пристрій (помилки показуємо)
xcrun simctl boot "$UDID" 2>&1 | grep -v "current state: Booted" || true
# 2) відкрити вікно Simulator: шукаємо всередині Xcode, бо розташування залежить від версії
XCODE_APP="$(dirname "$(dirname "$(xcode-select -p)")")"
SIMAPP=$(find "$XCODE_APP" -maxdepth 5 -name Simulator.app 2>/dev/null | head -1)
[ -z "$SIMAPP" ] && SIMAPP=$(mdfind "kMDItemFSName == 'Simulator.app'" 2>/dev/null | head -1)
if [ -n "$SIMAPP" ]; then open "$SIMAPP"; else echo "Simulator.app не знайдено — відкриваю проєкт у Xcode: натисніть Run (▶), Xcode сам запустить симулятор."; open MavkaUI.xcodeproj; fi
xcrun simctl bootstatus "$UDID" -b
APP=$(find build/ios -name "MavkaUI.app" -path "*iphonesimulator*" | head -1)
xcrun simctl install "$UDID" "$APP"
xcrun simctl launch "$UDID" studio.hutsalod.mavkaui
