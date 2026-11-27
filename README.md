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

| Що | Команда | Потрібно |
|---|---|---|
| Усі тести (рушій + компілятор + приклади) | `./scripts/test.sh` | `cc`, `python3` |
| iOS-симулятор (скомпільований застосунок) | `./scripts/ios-run-native.sh` | macOS, Xcode, `brew install xcodegen` |
| Android | `./scripts/android-run.sh` | Android SDK + NDK, `gradle`, емулятор або телефон |
| Режим VM у браузері (hot-reload-подібний перегляд) | `./run.sh dev examples/лічильник.м` | Docker |

Інший застосунок замість галереї: `./scripts/ios-run-native.sh examples/профіль.м`.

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
