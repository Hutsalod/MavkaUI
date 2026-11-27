# Архітектура

## Ідея

MavkaUI **не використовує нативні віджети**. Платформа дає лише поверхню для малювання,
дотики й вимірювання тексту. Усе інше робить власний рушій:

```mermaid
flowchart TB
    subgraph App["Застосунок (Мавка → C → машинний код)"]
        W["будувати() → дерево віджетів<br/>(об'єкти в пам'яті)"]
        S["стан: поля класу"]
    end
    subgraph Engine["Рушій engine/mavkaui.c (C, переносимий)"]
        RC["reconcile<br/>(перевикористання вузлів)"]
        LY["layout за обмеженнями<br/>(constraints ↓, розмір ↑)"]
        DL["display list<br/>RECT · TEXT · CLIP · CLIP_END"]
        HT["hit-test + scroll"]
    end
    subgraph Platform["Платформа"]
        IOS["iOS: MuiCanvas.swift<br/>MetalRenderer.swift"]
        AND["Android: MuiView.kt<br/>mui_jni.c"]
    end
    W --> RC --> LY --> DL --> IOS
    DL --> AND
    IOS -- "тап / pan / клавіатура" --> HT
    AND -- "тап / fling / клавіатура" --> HT
    HT -- "app_event / app_event_text" --> S
    S --> W
```

Основні поняття:

| Поняття | MavkaUI |
|---|---|
| `Widget` | вузол, який створює `будувати()` (`w_*` у `mavka_rt.h` → `mui_node_new`) |
| `Element` + reconcile | `reconcile()` у `mavkaui.c`: вузол того ж виду перевикористовується, змінене позначається `changed` |
| `RenderObject`, constraints | `layout()` із `Cons {minw,maxw,minh,maxh}`; піддерева без змін пропускаються |
| `setState` | кожна подія → `app_event` → повна перебудова дерева → reconcile |
| Skia / Impeller | Metal (iOS), `Canvas` (Android) малюють display list |
| dirty regions | `mui_take_dirty_rect`: рушій знає змінену ділянку (на GPU перемальовується кадр цілком) |

## Конвеєр: від `.м` до екрана

<p align="center">
  <img src="schema-vm.svg" alt="Схема роботи: VM, запасна компіляція і один кадр" width="100%">
</p>

```mermaid
flowchart TD
    SRC["examples/галерея.м"] --> VMSRC["widgets.mvk + застосунок"]
    VMSRC --> MACH["Машина Мавки 1.2.0 (оригінал з GitHub)<br/>лексер, парсер, виконання"]
    MACH --> TREE["текстове дерево + кінець_кадру"]
    TREE --> ENG["engine/mavkaui.c<br/>reconcile, layout, hit-test, анімації"]
    ENG --> IOSV["iOS: Metal + Swift"]
    ENG --> ANDV["Android: Canvas + Kotlin/JNI"]
    SRC -. "запасний шлях" .-> LEX["mavkac.py: лексер + парсер"]
    LEX --> CHK{"підмножина мови?"}
    CHK -- "ні" --> ERR["помилка з номером рядка"]
    CHK -- "так" --> APPC["app.c + mavka_rt.h"]
    APPC --> CC["clang / NDK разом з mavkaui.c"]
    CC --> TST["тести: ASan + UBSan, test-vm.sh"]
```

### Запасний шлях: компіляція в C (без Машини)

Кроки (`scripts/ios-run-native.sh`):

1. `tools/mavkac.py examples/X.м -o ios/Native/app.c` — Мавка → C.
2. `xcodegen generate --spec project-native.yml` — створює `.xcodeproj` (він не зберігається в git).
3. `xcodebuild` збирає C (рушій + app.c) і Swift (`MuiCanvas`, `MetalRenderer`) в один бінарник.
4. `simctl install/launch` запускає в симуляторі.

Для Android (`scripts/android-run.sh`): те саме, але `app.c` потрапляє в `android/app/src/main/cpp`,
`CMakeLists.txt` збирає `libmavkaui.so`, а Kotlin-клас `MuiView` викликає його через JNI.

### Основний шлях: режим VM

Застосунок виконує **справжня Машина Мавки 1.2.0** (оригінал; `run.sh ios-export` завантажує її з GitHub на
закріпленому коміті й перекладає в C). Вона друкує дерево віджетів текстом, рушій парсить його (`mui_set_tree`), події йдуть
назад у stdin:

```mermaid
sequenceDiagram
    participant B as Браузер / iOS
    participant H as Хост (dev_server.py / MavkaRuntime.swift)
    participant V as VM Мавки (widgets.mvk + застосунок)
    B->>H: подія (тап по кнопці)
    H->>V: рядок у stdin
    V->>V: при_події → будувати()
    V-->>H: текстове дерево + «кінець_кадру»
    H-->>B: перемальовка
```

Режим VM інтерпретує код, тому **швидкодія гірша**, ніж у скомпільованому, а застосунок більший приблизно
на 0,2 МБ (сама Машина). Підтримує всі 20 віджетів і `Перехід`, ввід у поле (три рядки: `~~`, подія, `=текст`).
Паритет із `mavkac` перевіряє `scripts/test-vm.sh`. Деталі: [BUILD.md](BUILD.md).

## Один кадр

```mermaid
sequenceDiagram
    participant U as Палець
    participant P as Платформа (MuiCanvas / MuiView)
    participant E as Рушій
    participant A as Застосунок (app.c)
    participant G as GPU
    U->>P: тап
    P->>E: mui_hit_test(x, y)
    E-->>P: "додати" (подія кнопки)
    P->>A: app_event("додати")
    A->>A: при_події → змінює поля
    P->>A: app_build()
    A-->>P: нове дерево вузлів
    P->>E: mui_set_root(дерево)
    E->>E: reconcile: що змінилось?
    P->>E: mui_layout(ширина, висота)
    E->>E: layout тільки змінених піддерев
    E-->>P: display list + брудний прямокутник
    P->>G: малювання команд
```

Скрол (pan) обходить застосунок: `mui_scroll` лише зсуває `scroll_y` у вузлі й оновлює display list —
без перебудови дерева.

## Рушій

Файл `engine/mavkaui.c` (~600 рядків C), інтерфейс `engine/mavkaui.h`.

| Функція | Призначення |
|---|---|
| `mui_create(measure, user)` | створити рушій; платформа передає функцію вимірювання тексту |
| `mui_set_root(e, node)` / `mui_set_tree(e, text)` | нове дерево (напряму або текстом), reconcile |
| `mui_node_new / mui_node_add` | будувати дерево з коду (використовує скомпільований застосунок) |
| `mui_layout(e, w, h)` | розкладка й побудова display list |
| `mui_display_list(e, &n)` | команди `MUI_RECT`, `MUI_TEXT`, `MUI_CLIP`, `MUI_CLIP_END` |
| `mui_hit_test / mui_hit_field` | подія кнопки / перемикача / вкладок / «назад» або поле під точкою |
| `mui_scroll(e, x, y, dy)` | зсув найглибшого списку під точкою |
| `mui_take_dirty_rect` | змінена ділянка для часткового перемалювання |
| `mui_stats_laid_out` | скільки вузлів перераховано (для тестів інкрементальності) |

### Розкладка

Constraints йдуть вниз, розмір — вгору . `Колонка`/`Рядок` — flex із двома проходами:

1. Діти без `Розтягнути` отримують вільне обмеження по головній осі й вимірюються.
2. Залишок простору ділиться порівну між `Розтягнути`.
3. За `головна` вісь вирівнюється (`початок`, `центр`, `кінець`, `між`, `навколо`), за `поперечна` —
   (`початок`, `центр`, `кінець`, `розтягнути`); між дітьми додається `проміжок`.

Вузол, чиї обмеження й вміст не змінились, **не перераховується** (кеш обмежень).

### Текст

Платформа вимірює текст (`UIFont` / `Paint`); рушій розбиває довгі рядки по словах (жадібний перенос)
і видає по команді `MUI_TEXT` на кожен рядок.

### Прокрутка

`Прокрутка` кладе дітей стовпчиком, обрізає їх прямокутником (`MUI_CLIP`…`MUI_CLIP_END`), пропускає
невидимих (culling) і зберігає `scroll_y`. Hit-test враховує зсув.

## Рантайм скомпільованого коду (`engine/mavka_rt.h`)

- **`MV`** — теговане значення (`NIL/NUM/STR/LIST/NODE`).
- **Арена**: усі тимчасові значення (рядки, списки, вузли) живуть до наступного `app_event`/`app_build`,
  потім звільняються одним `mv_arena_reset()`.
- **Поля об'єктів** (стан) зберігаються довго: `mv_set` копіює рядок і звільняє старий.
- Віджети `w_*` одразу створюють вузли рушія (`mui_node_new`) — це і є «віджети як об'єкти в пам'яті».

## Платформи

| | iOS | Android |
|---|---|---|
| Поверхня | `MTKView` (Metal) + запасний CoreGraphics | `View.onDraw(Canvas)` |
| Малювання | SDF-прямокутники, текст як `r8Unorm`-текстура (кеш), scissor для `CLIP` | `drawRoundRect`, `drawText`, `clipRect` |
| Жести | `UITapGestureRecognizer`, `UIPanGestureRecognizer` + інерція на `CADisplayLink` | `GestureDetector`, `OverScroller` |
| Клавіатура | прихований `UITextField` | власний `InputConnection` |
| Міст до C | bridging header | JNI (`mui_jni.c`) |

Рушій працює в «точках» (dp); платформа множить на щільність пікселів.
