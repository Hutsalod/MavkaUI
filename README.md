<p align="center">
  <img src="docs/banner.svg" alt="MavkaUI — UI-фреймворк мовою Мавка" width="100%">
</p>

<p align="center">
  <img alt="Платформи" src="https://img.shields.io/badge/платформи-iOS%20%7C%20Android-0057B7?style=flat-square">
  <img alt="Мова" src="https://img.shields.io/badge/застосунки-Мавка-FFD700?style=flat-square&labelColor=0b2a5b">
  <img alt="Рушій" src="https://img.shields.io/badge/рушій-C-0b2a5b?style=flat-square">
  <img alt="Рендер" src="https://img.shields.io/badge/GPU-Metal-0057B7?style=flat-square">
  <img alt="Ліцензія" src="https://img.shields.io/badge/ліцензія-MIT-FFD700?style=flat-square&labelColor=0b2a5b">
</p>

# MavkaUI

Експериментальний UI-фреймворк для **iOS і Android**, де застосунки пишуться
українською мовою програмування **[Мавка](https://github.com/mavka-ukr/mavka)**.

Власний рендер-рушій (нативні віджети платформи не використовуються): дерево віджетів як об'єкти
в пам'яті → розкладка за обмеженнями → список команд малювання → GPU (Metal на iOS, `Canvas` на Android).
Застосунок на Мавці виконує **справжня Машина Мавки** (оригінал з [mavka-ukr/mavka](https://github.com/mavka-ukr/mavka)):
вона друкує дерево віджетів текстом, а рушій на C його малює. Запасний шлях без Машини: `mavkac` компілює
підмножину Мавки в C і далі в машинний код. Обидва шляхи перевіряє `scripts/test-vm.sh`: кадри мають збігатися.

```mavka
клас Лічильник
  значення

  дія чародія(початок)
    я.значення = початок
  кінець

  дія при_події(подія)
    якщо подія == "додати"
      я.значення = я.значення + 1
    кінець
  кінець

  дія будувати()
    вернути Екран("Лічильник",
      Колонка([
        ВеликийТекст("%(я.значення)"),
        Кнопка("Додати +1", "додати"),
      ])
    )
  кінець
кінець

запустити(Лічильник(3))
```

## Скріншоти

Справжній запуск в iOS Simulator (iPhone 17): застосунок на Мавці, малюється через Metal.

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/ios-counter.png" width="280" alt="Лічильник"><br><sub><code>examples/лічильник.м</code></sub></td>
    <td align="center"><img src="docs/screenshots/ios-settings.png" width="280" alt="Вибір і стан: перемикач, прапорець, прогрес"><br><sub>галерея → «Вибір і стан»: стрілка «назад», перемикач, прапорець, прогрес</sub></td>
    <td align="center"><img src="docs/screenshots/ios-calculator.png" width="280" alt="Калькулятор"><br><sub><code>examples/калькулятор.м</code>: кольорові кнопки, число праворуч, сітка на весь екран</sub></td>
  </tr>
</table>

## Схема роботи: VM і запасна компіляція

<p align="center">
  <img src="docs/schema-vm.svg" alt="Схема: від коду на Мавці через Машину до екрана і один кадр у роботі" width="100%">
</p>

Докладно: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Швидкий старт

### Що потрібно

| Інструмент | Для чого |
|---|---|
| macOS, Xcode (з iOS Simulator) | запуск на iOS |
| `brew install xcodegen` | генерація Xcode-проєкту |
| Docker Desktop | лише режим VM і перегляд у браузері |
| `cc`, `python3` | тести |
| Android Studio (SDK + NDK), `gradle` | лише Android |

Один раз після клонування зробіть скрипти виконуваними:

```
chmod +x scripts/*.sh run.sh
```

### Запуск на iOS

Нативний режим: `mavkac` перекладає код у C, без Машини Мавки. Найшвидший старт:

```
./scripts/ios-run-native.sh examples/калькулятор.м
```

Режим VM: застосунок виконує справжня Машина Мавки, а рушій малює її текстове дерево. Якщо
`ios/MavkaCore` немає, скрипт сам завантажить Машину з GitHub і перекладе її в C (потрібен Docker,
перший раз це кілька хвилин):

```
./scripts/ios-run.sh examples/калькулятор.м
```

Замість `калькулятор.м` підставте будь-який файл з `examples/`. Без аргументу нативний скрипт запускає галерею.
`ios-run.sh` перезаписує `ios/App/Resources/*.mvk`: ці зміни комітити не треба
(`git checkout ios/App/Resources`).

На справжній iPhone відкрийте згенерований `MavkaUINative.xcodeproj` (нативний режим) або
`MavkaUI.xcodeproj` (VM) у Xcode, оберіть свою команду підпису у Signing & Capabilities і натисніть Run.

### Запуск на Android

Android працює лише в нативному режимі (`mavkac` перекладає код у C, рушій збирається через NDK). Режиму VM на Android поки немає.

1. Встановіть Android Studio. У SDK Manager поставте Android SDK Platform, **NDK (Side by side)** і CMake.
2. Запустіть емулятор (Device Manager) або підключіть телефон з увімкненим налагодженням за USB. Перевірте, що `adb devices` бачить пристрій.
3. Якщо Gradle не знаходить SDK, створіть `android/local.properties` з рядком `sdk.dir=/шлях/до/Android/sdk`.
4. Запустіть:

```
./scripts/android-run.sh examples/калькулятор.м
```

Скрипт створює `android/app/src/main/cpp/app.c`, за потреби генерує `gradlew` (потрібен `gradle`, `brew install gradle`),
збирає `libmavkaui.so` для `arm64-v8a` і `x86_64`, ставить APK і запускає застосунок.
Без аргументу запускається галерея. Можна також відкрити папку `android` в Android Studio й натиснути Run
(спершу виконайте крок з `mavkac` нижче).

> Android-частину ще не збирали й не запускали на пристрої: версії плагінів Gradle в `android/build.gradle.kts`
> можуть знадобитись підправити під вашу Android Studio.

### Windows

- **iOS на Windows неможливий:** Xcode й Simulator є лише на macOS.
- **Android на Windows можливий.** Скрипти `.sh` потребують bash, тому є два способи:
  - **WSL2 (рекомендовано):** встановіть Ubuntu у WSL, а в ній `python3`, `gcc` і `gradle`. Тоді працюють `./scripts/test.sh`
    і `./scripts/test-vm.sh`. Для Android через WSL потрібен `adb`, що бачить ваш пристрій
    (найпростіше підключити емулятор із Windows-версії Android Studio до адреси `adb` хоста).
  - **Без bash, у PowerShell:** виконайте кроки скрипта вручну з кореня репозиторію (потрібні Python 3, JDK 17, Android Studio з NDK і `adb` у `PATH`):

```
python tools\mavkac.py examples\калькулятор.м -o android\app\src\main\cpp\app.c
cd android
gradle wrapper --gradle-version 8.7
.\gradlew.bat installDebug
adb shell am start -n studio.hutsalod.mavkaui/.MainActivity
```

`gradle wrapper` потрібен лише раз. Режим VM (Docker) і перегляд у браузері теж запускаються через WSL2 з Docker Desktop.

### Інші команди

| Що | Команда | Потрібно |
|---|---|---|
| Усі тести (рушій, компілятор, приклади) | `./scripts/test.sh` | `cc`, `python3` |
| Паритет VM і `mavkac`: кадри мають збігатися | `bash scripts/test-vm.sh` | `cc`, `python3` (Машину збере сам) |
| Android | `./scripts/android-run.sh examples/стрічка.м` | Android SDK + NDK, `gradle`, емулятор |
| Перегляд у браузері (спрощений макет) | `./run.sh dev examples/калькулятор.м` | Docker |

Докладно про збірку й проблеми: [docs/BUILD.md](docs/BUILD.md).

## Віджети (20)

`Екран` · `Колонка` · `Рядок` · `Відступ` · `Текст` · `ВеликийТекст` · `Кнопка` · `Прокрутка` ·
`Розтягнути` · `Поля` · `Стек` · `Картка` · `Поле` · `Роздільник` · `Перемикач` · `Прапорець` ·
`Прогрес` · `Значок` · `Вкладки` · `Перехід`

Сигнатури, параметри й приклади: [docs/WIDGETS.md](docs/WIDGETS.md).
Усі вони показані в застосунку-галереї `examples/галерея.м` (вкладки, «назад», 7 сторінок, анімації переходів).

## Приклади

| Файл | Що показує |
|---|---|
| `examples/галерея.м` | навігація (вкладки + «назад») і всі віджети |
| `examples/лічильник.м` | класичний лічильник, стан і події |
| `examples/стрічка.м` | список із прокруткою, додавання елементів |
| `examples/калькулятор.м` | калькулятор: + - * /, кнопки в рядках, ділення на нуль; перевіряється `test-vm.sh` |
| `examples/нотатки.м` | текстове поле й клавіатура |
| `examples/профіль.м` | вирівнювання та перенос тексту |
| `examples/налаштування.м` | перемикач, прапорець, прогрес |

## Структура репозиторію

```
engine/            C-рушій: reconcile, layout, display list, hit-test, scroll (mavkaui.c/.h)
                   + mavka_rt.h (рантайм скомпільованого коду) + tests/
tools/mavkac.py    компілятор підмножини Мавки → C
tools/dev_server.py, render.py   режим VM у браузері (Docker)
mavka-ui/          бібліотека віджетів Мавки для режиму VM (widgets.mvk)
examples/          застосунки на Мавці
ios/               Swift: MuiCanvas (жести, клавіатура), MetalRenderer; проєкти для XcodeGen
android/           Kotlin + JNI + CMake: MuiView (Canvas, жести, клавіатура)
scripts/           збірка, запуск, тести
docs/              документація
```

## Ліцензія

MIT, див. [LICENSE](LICENSE). Мавка та її компілятор Ціль — окремі проєкти зі своїми ліцензіями;
цей репозиторій їх не містить (режим VM завантажує їх у Docker-образ під час збірки).
