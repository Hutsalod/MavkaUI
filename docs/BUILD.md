# Збірка і запуск

## Тести (без Docker, Xcode та Android)

```
./scripts/test.sh
```

Потрібні лише `cc` (gcc або clang) і `python3`. Два етапи, обидва під AddressSanitizer + UBSan:

1. `engine/tests/test_engine.c` — розкладка, reconcile, інкрементальність, прокрутка, flex, перенос
   тексту, поле, стек, картка.
2. `scripts/test-compiler.sh` — кожен приклад з `examples/` компілюється в C і проганяється з рушієм:
   лічильник, стрічка, нотатки, профіль, налаштування, галерея (навігація й усі віджети).

Ті самі тести запускає GitHub Actions (`.github/workflows/ci.yml`).

## iOS

Основний режим: **VM**. Застосунок виконує справжня Машина Мавки, а рушій малює її текстове дерево.
Потрібні Xcode, iOS Simulator, `brew install xcodegen` і Docker (лише щоб завантажити Машину з GitHub):

```
./scripts/ios-run.sh [examples/файл.м]
```

`ios/MavkaCore/{src,include,host}` не лежать у репозиторії (`.gitignore`): `run.sh ios-export` клонує
`mavka-ukr/mavka` на закріпленому коміті `c9b8ba2` (див. `Dockerfile`), перекладає в C і кладе сюди. Якщо папки немає,
`ios-run.sh` і `build-vm.sh` запускають цей експорт самі.

Щоб запустити на телефоні, відкрийте згенерований `MavkaUI.xcodeproj` у Xcode й оберіть свою команду підпису.

### Запасний режим: компіляція в C (без Машини)

```
./scripts/ios-run-native.sh                    # галерея
./scripts/ios-run-native.sh examples/профіль.м # інший приклад
```

Скрипт:

1. компілює `.м` → `ios/Native/app.c` (`mavkac`);
2. генерує `MavkaUINative.xcodeproj` з `project-native.yml`;
3. збирає (`xcodebuild`, повний лог у `build/ios-native-build.log`; при помилці **стару збірку не
   встановлює** й показує рядки `error:`);
4. завантажує симулятор, встановлює й запускає `studio.hutsalod.mavkauinative`.

## Android

```
./scripts/android-run.sh                       # галерея, режим VM (основний)
./scripts/android-run.sh examples/стрічка.м
./scripts/android-run.sh examples/стрічка.м native   # запасний режим без Машини
```

Потрібні Android Studio (SDK + NDK), `gradle` (скрипт створить `gradlew`) і запущений емулятор або
телефон з увімкненим налагодженням (`adb devices`). Скрипт компілює `.м` → `android/app/src/main/cpp/app.c`,
збирає `libmavkaui.so` через CMake (`arm64-v8a`, `x86_64`), встановлює APK й запускає `MainActivity`.

> Android-частину написано, але **ще не збирали й не запускали**. Версії плагінів Gradle в
> `android/build.gradle.kts` можуть знадобитись підправити під вашу Android Studio.

## Режим VM у браузері (Docker)

```
./run.sh                       # зібрати образ і прогнати тести Мавки
./run.sh examples/файл.м       # виконати файл Мавки (справжня VM)
./run.sh dev examples/лічильник.м   # живий перегляд: http://localhost:8765
```

`./run.sh` збирає образ із Мавкою 1.2.0 (компілятор Ціль 0.86.0 працює лише на Linux x86_64, тож на
Apple Silicon Docker запускає `linux/amd64`). `dev` тримає **одну постійну VM**, перетворює її текстове
дерево на HTML-мокап і пересилає кліки як події. Підтримуються віджети до `Поле` включно.

## Структура скриптів

| Скрипт | Призначення |
|---|---|
| `scripts/test.sh` | усі тести (рушій + компілятор + приклади) |
| `scripts/test-compiler.sh` | компіляція прикладів і тести застосунків |
| `scripts/ios-run.sh` | iOS, режим VM (основний) |
| `scripts/ios-run-native.sh` | iOS, запасний режим: Мавка → C → Xcode → симулятор |
| `scripts/export-ios-sources.sh` | Мавка (Ціль) → C для Xcode (через `./run.sh ios-export`) |
| `scripts/pick-sim.sh` | вибір iPhone-симулятора |
| `scripts/android-run.sh` | Android: режим VM (основний) або `native` (Мавка → C → NDK) → APK → запуск |
| `run.sh` | Docker: тести Мавки, запуск `.м`, `dev`, `ios-export` |

## Типові проблеми

- **`permission denied` на скрипті** — `chmod +x scripts/*.sh run.sh`.
- **Застосунок у симуляторі «не змінився»** — збірка могла впасти; дивіться `build/ios-native-build.log`.
- **Docker не запущено** — `run.sh` пробує відкрити Docker Desktop сам.
- **`xcodegen: command not found`** — `brew install xcodegen`.

## Режим VM як основний (справжня Машина Мавки)

```bash
./scripts/build-vm.sh     # збирає ios/MavkaCore у build/vm-<ОС>/mavka (потрібен лише cc)
./scripts/test-vm.sh      # кожен приклад: VM + widgets.mvk проти mavkac, кадри мають збігатися
```

Машина закріплена на версії 1.2.0. `mavkac` лишається окремим запасним шляхом (компіляція підмножини в C).
