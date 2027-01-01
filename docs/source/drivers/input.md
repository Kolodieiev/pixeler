### Драйвер вводу (`src/driver/input/`)

Майже будь-який пристрій на базі Pixeler потребує зчитування та обробки користувацького вводу — чи то портативна ігрова консоль, аудіопрогравач, пульт керування або сенсорна панель.

У користувацькому коді вся робота з вводом виконується через глобальний об'єкт **`_input`** (`pixeler::Input`), який об'єднує кілька незалежних джерел:

* **Прямі кнопки GPIO (`Button`):** тактові (з `INPUT_PULLUP`, активний рівень `LOW`) або ємнісні сенсорні кнопки, підключені до пінів мікроконтролера ESP.
* **Зовнішній ввід по I2C (`ExtInput`):** зчитування стану кнопок із допоміжного мікроконтролера-співпроцесора по шині I2C.
* **Сенсорний екран (`ITouchscreen`):** ємнісні контролери **`GT911`** та **`AXS15231B`**.
* **Фізична USB-клавіатура:** через підсистему USB Host (`_usb` / `UsbHostCore`) на чипах із підтримкою USB-OTG (ESP32-S3, ESP32-P4 тощо).

Перші два варіанти (прямі GPIO та `EXT_INPUT`) є взаємовиключними. Тачскрін і USB-клавіатура працюють незалежно та можуть комбінуватися з будь-яким основним джерелом вводу.

<br>

#### Реєстрація кнопок (GPIO)

Усі віртуальні кнопки та таймінги налаштовуються у файлі `src/config/input_config.h`.

Якщо кнопки підключені безпосередньо до пінів ESP, макрос `EXT_INPUT` повинен бути закоментований. Реєстрація виконується через перелік `BtnID` у просторі імен `pixeler` та макрос `BUTTONS_TMPL`:

```cpp
namespace pixeler
{
  // 1. Реєструємо ідентифікатори та прив'язуємо їх до пінів GPIO
  enum BtnID : uint8_t
  {
    BTN_OK = 10,
    BTN_LEFT = 12,
    BTN_RIGHT = 13,
  };
}

// 2. Створюємо мапу кнопок: Button(pin_id, is_touch)
#define BUTTONS_TMPL                         \
  {                                          \
      {BTN_OK, Button(BTN_OK, false)},       \
      {BTN_LEFT, Button(BTN_LEFT, false)},   \
      {BTN_RIGHT, Button(BTN_RIGHT, true)},  \
  }
```

##### Таймінги та поріг сенсорних кнопок (`input_config.h`)

| Макрос | Призначення |
| :--- | :--- |
| `BTN_TOUCH_TRESHOLD` | Поріг спрацювання ємнісних сенсорних кнопок (`touchRead`). На класичній ESP32 значення при дотику **зменшується** (`< BTN_TOUCH_TRESHOLD`), а на ESP32-S3 та новіших — **збільшується** (`> BTN_TOUCH_TRESHOLD`). |
| `PRESS_DURATION_TIME_MS` | Час утримання (мс), після якого кнопка переходить у стан довгого натискання (`isPressed`). |
| `HOLD_LOCK_TIME_MS` | Час автоматичного блокування (мс) після спрацювання `isHolded`. |
| `CLICK_LOCK_TIME_MS` | Час автоматичного блокування (мс) після спрацювання `isReleased` або жесту `getSwipe`. |
| `PRESS_LOCK_TIME_MS` | Час автоматичного блокування (мс) після спрацювання `isPressed`. |

<br>

#### Зчитування вводу по шині I2C (`ExtInput` / Співпроцесор)

Цей спосіб використовується, якщо для опитування кнопок задіяно окремий допоміжний мікроконтролер.

Для його налаштування необхідно:
1. Запрограмувати допоміжний МК як ведений пристрій (Slave) на шині I2C.
2. Налаштувати піни I2C та адресу пристрою у файлах `src/config/i2c_config.h` та `src/config/coprocessor_config.h`.
3. Розкоментувати `#define EXT_INPUT` у `input_config.h`. Кількість байтів стану кнопок визначається автоматично за зареєстрованими в `BUTTONS_TMPL` кнопками (1 байт = 8 кнопок).
4. У переліку `BtnID` вказати позицію біта кожної кнопки (зліва направо, починаючи з `0`).

##### Протокол обміну командами по I2C

Основний МК (ведучий) надсилає команди, де першим байтом завжди передається код із `CoprocessorCMD`:

| Команда (`CoprocessorCMD`) | Опис |
| :--- | :--- |
| `CCPU_CMD_ENABLE` | Необов'язкова. Увімкнення пристрою/периферії. |
| `CCPU_CMD_DISABLE` | Необов'язкова. Вимкнення пристрою/периферії. |
| `CCPU_CMD_PIN_ON` | Необов'язкова. Встановити пін у логічну 1. |
| `CCPU_CMD_PIN_OFF` | Необов'язкова. Встановити пін у логічний 0. |
| `CCPU_CMD_GET_BTNS_STATE` | **Обов'язкова.** Запит поточного стану всіх кнопок. |
| `CCPU_CMD_BTN_OFF` | **Обов'язкова.** Команда на деініціалізацію/вимкнення конкретної кнопки (для енергоощадження). |
| `CCPU_CMD_BTN_ON` | **Обов'язкова.** Команда на увімкнення конкретної кнопки. |

Команда `CCPU_CMD_GET_BTNS_STATE` очікує у відповідь масив байтів (1 байт на кожні 8 позицій кнопок), у яких упаковано стан усіх кнопок (кожен біт відповідає кнопці в порядку їх реєстрації). Наприклад, для 1 байта (до 8 кнопок):
* `0b10000000` — натиснута лише кнопка на позиції `0`.
* `0b01000010` — активні кнопки на позиціях `1` та `6`.
* Зайві біти понад кількість зареєстрованих кнопок автоматично ігноруються.

<br>

#### Обробка вводу в контексті

Стан кнопок та тачскріна є актуальним **тільки в методі `update()`** і не повинен перевірятися в `loop()`. Під час завантаження нового контексту стан усіх кнопок автоматично скидається.

Pixeler дозволяє одночасно перевіряти кілька кнопок, що зручно для реалізації комбінацій при обмеженій кількості пінів:

```cpp
void MenuContext::update()
{
  // 1. Перевіряємо довге затискання (утримання довше PRESS_DURATION_TIME_MS)
  if (_input.isPressed(BtnID::BTN_BACK))
  {
    // Дія при довгому утримуванні
  }
  // 2. Перевіряємо, чи кнопка затиснута зараз
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    // Дія при утримуванні
  }
  // 3. Перевіряємо короткий клік (натиснуто та відпущено)
  else if (_input.isReleased(BtnID::BTN_DOWN))
  {
    // Дія при кліку
  }
}
```

::: {warning}
**Важливо:** метод `isPressed()` спрацьовує, коли кнопка перебуває в утриманому стані (`isHolded()`), тому для однієї й тієї самої кнопки `isPressed()` **завжди має перевірятися раніше** за `isHolded()`. Інакше `isHolded()` спрацює першим, заблокує кнопку, і умова `isPressed()` ніколи не виконається.
:::

<br>

#### Блокування кнопок та програмне вимкнення

Після успішного зчитування події (`isHolded`, `isPressed` або `isReleased`) фреймворк автоматично блокує відповідну кнопку на заданий час, щоб запобігти випадковим подвійним спрацьовуванням. Таймінги блокування можна змінювати «на льоту»:

```cpp
// Встановити час блокування в мілісекундах для різних подій
_input.setHoldLockTime(200);   // Після спрацювання isHolded
_input.setClickLockTime(150);  // Після спрацювання isReleased
_input.setPressLockTime(800);  // Після спрацювання isPressed
```

Окремі кнопки також можна тимчасово вимикати (переводить GPIO-пін у високоімпедансний режим `INPUT` або надсилає `CCPU_CMD_BTN_OFF` співпроцесору), що корисно під час блокування екрана чи для зменшення енергоспоживання:

```cpp
_input.disableBtn(BtnID::BTN_BACK);  // Вимкнути кнопку
_input.enableBtn(BtnID::BTN_BACK);   // Увімкнути кнопку знову
```

Для відлагодження апаратної підтяжки фізичних пінів доступний службовий метод `_input.__printPinMode(pin_id)`, який виводить у лог поточний режим IOMUX (`Pull-up`, `Pull-down` або `floating`).

<br>

#### Сенсорний ввід (Тачскрін)

Pixeler підтримує ємнісні сенсорні екрани через спільний інтерфейс `ITouchscreen` і два вбудовані драйвери на шині I2C (`I2C_Bus::getBus(0)`):

* **`GT911`** (`#define GT911_DRIVER`) — I2C-адреса `0x5D` (альтернативна `0x14`), автоматичне налаштування роздільної здатності в конфігурації чипа.
* **`AXS15231B`** (`#define AXS15231B_DRIVER`) — I2C-адреса `0x3B`.

##### Налаштування в `input_config.h`

```cpp
#define TOUCHSCREEN_SUPPORT
#ifdef TOUCHSCREEN_SUPPORT
#define TOUCH_ROTATION ROTATION_0  // ROTATION_0 / ROTATION_90 / ROTATION_180 / ROTATION_270
#define TOUCH_WIDTH 320
#define TOUCH_HEIGHT 480

// Оберіть один із драйверів:
// #define GT911_DRIVER
#define AXS15231B_DRIVER

#define PIN_TOUCH_INT 3
#define PIN_TOUCH_RST 12
#endif
```

Піни шини I2C (`PIN_I2C_SDA`, `PIN_I2C_SCL`) задаються у `src/config/i2c_config.h`.

##### Методи тачскріна в `Input`

```cpp
// Перевірка стану дотику (з автоматичним блокуванням на HOLD/PRESS/CLICK_LOCK_TIME_MS)
bool isTouchPressed  = _input.isPressed();
bool isTouchHolded   = _input.isHolded();
bool isTouchReleased = _input.isReleased();

// Координати точки початку дотику (вже повернуті відповідно до TOUCH_ROTATION)
uint16_t x = _input.getTouchX();
uint16_t y = _input.getTouchY();

// Розпізнавання жестів гортання (поріг зміщення > 30 пікселів)
ITouchscreen::Swipe swipe = _input.getSwipe();
```

Підтримуються значення `ITouchscreen::SWIPE_NONE`, `SWIPE_U` (вгору), `SWIPE_D` (вниз), `SWIPE_L` (вліво) та `SWIPE_R` (вправо). Логіка жестів побудована за принципом переміщення контенту (наприклад, свайп згори вниз повертає `SWIPE_U`).

<br>

#### Ввід із фізичної USB-клавіатури

::: {note}
Класична ESP32 не має апаратного контролера USB-OTG, тому підключення USB-клавіатури можливе лише на чипах із підтримкою USB-OTG (наприклад, **ESP32-S3**, **ESP32-P4**). При спробі увімкнути `KEYBOARD_SUPPORT` на звичайній ESP32 компіляція завершиться помилкою.
:::

Для активації підтримки розкоментуйте `#define KEYBOARD_SUPPORT` у файлі `src/config/input_config.h`. Під капотом `Input` взаємодіє з глобальним менеджером **`_usb`** (`UsbManager`) та драйвером **`UsbHostCore`** (докладніше див. [Драйвер USB](usb.md)).

##### Динамічне керування ресурсами (лінива ініціалізація)

Саме по собі увімкнення `KEYBOARD_SUPPORT` **не** запускає USB Host на старті системи і не витрачає RAM, доки немає активних підписників:

* **Ініціалізація при підписці:** під час першого виклику `_input.onKeyPressed(...)` або `_input.onKeyReleased(...)` драйвер вводу викликає `_usb.attachKeyboard(...)`. Якщо порт USB не зайнятий режимом кардрідера (`CARD_READER`), `UsbManager` запускає `UsbHostCore` (задача FreeRTOS: стек 8 КБ, пріоритет 10, ядро 1).
* **Заміна та відписка:** `onKeyPressed()` і `onKeyReleased()` чекають завершення поточного обробника під спільним м'ютексом. Після повернення старий обробник цієї підписки більше не викликається. Змінюйте підписки із задачі UI: спроба зробити це зсередини обробника клавіатури перезавантажить пристрій. Не очікуйте завершення роботи UI в обробнику.
* **Автоматичне звільнення ресурсів:** щойно обидві підписки (`onKeyPressed` і `onKeyReleased`) скинуто в `nullptr`, `Input` викликає `_usb.detachKeyboard()`. Якщо в `UsbManager` немає інших активних USB Host-споживачів (наприклад, MSC Host), USB Host зупиняється, звільняє RAM і повертає USB PHY контролеру USB-Serial/JTAG.

::: {warning}
**Важливо:** якщо ви підписалися на обидві події (`onKeyPressed` та `onKeyReleased`), для відключення клавіатури та звільнення ресурсів необхідно передати `nullptr` в **обидва** методи.
:::

##### Доступні коди клавіш (`Input::KeyCode`)

Для зручної обробки службових клавіш у класі `Input` визначено перелік `Input::KeyCode`:

| Константа | Код (HID) | Клавіша |
| :--- | :--- | :--- |
| `Input::KEY_UP_ARROW` | `0x52` | Стрілка вгору |
| `Input::KEY_DOWN_ARROW` | `0x51` | Стрілка вниз |
| `Input::KEY_LEFT_ARROW` | `0x50` | Стрілка вліво |
| `Input::KEY_RIGHT_ARROW` | `0x4F` | Стрілка вправо |
| `Input::KEY_PRINT_SCREEN` | `0x46` | Print Screen |
| `Input::KEY_ENTER` | `0x28` | Enter (основна клавіатура) |
| `Input::KEY_ENTER_KP` | `0x58` | Enter (цифровий блок Numpad) |
| `Input::KEY_ESCAPE` | `0x29` | Escape |
| `Input::KEY_BACKSPACE` | `0x2A` | Backspace |
| `Input::KEY_TAB` | `0x2B` | Tab |

##### Підписка на події та вибір розкладки

Доступні методи `onKeyPressed()`, `onKeyReleased()` та `setKeyboardLayout()`. Підтримуються дві розкладки з `UsbTypes.h`: `pixeler::USB_KEYBOARD_LAYOUT_EN_US` та `pixeler::USB_KEYBOARD_LAYOUT_UK_UA` (для сумісності також доступні псевдоніми `ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US` / `ESP_USB_HOST_KEYBOARD_LAYOUT_UK_UA` та `EspUsbHostKeyboardEvent` як псевдонім `pixeler::UsbKeyboardEvent`).

`setKeyboardLayout()` зберігає вибрану розкладку у `UsbManager` і застосовує її одразу, якщо USB Host уже активний, або під час наступного запуску.

Колбеки клавіатури виконуються в контексті задачі USB Host, тому будь-які зміни UI, стану контексту або переходи між контекстами повинні передаватися в основний потік через `self->post(...)`:

```cpp
MenuContext::MenuContext()
{
  // ... ініціалізація віджетів ...

#if defined(KEYBOARD_SUPPORT)
  _input.setKeyboardLayout(pixeler::USB_KEYBOARD_LAYOUT_EN_US);
  _input.onKeyPressed(keyPressedHandler, this);
#endif
}

void MenuContext::keyPressedHandler(const pixeler::UsbKeyboardEvent& event, void* arg)
{
  MenuContext* self = static_cast<MenuContext*>(arg);

  // За потреби можна перевіряти модифікатори:
  // const bool ctrl  = (event.modifiers & (0x01 | 0x10)) != 0; // LCTRL | RCTRL
  // const bool shift = (event.modifiers & (0x02 | 0x20)) != 0; // LSHIFT | RSHIFT
  // const bool alt   = (event.modifiers & (0x04 | 0x40)) != 0; // LALT | RALT

  switch (event.keycode)
  {
    case Input::KEY_UP_ARROW:
      self->post([self]() { self->up(); });
      return;

    case Input::KEY_DOWN_ARROW:
      self->post([self]() { self->down(); });
      return;

    case Input::KEY_ENTER:
      self->post([self]() { self->ok(); });
      return;

    case Input::KEY_ESCAPE:
      self->post([self]()
      {
        self->_last_sel_item_pos = 0;
        // Відписуємось перед переходом у контекст, якому клавіатура не потрібна
        _input.onKeyPressed(nullptr, nullptr);
        self->openContext(new HomeContext());
      });
      return;
  }
}
```

##### Коректне звільнення ресурсів при переході між контекстами

::: {warning}
**Не відписуйтесь від клавіатури в деструкторі контексту (`~MyContext()`).**
Під час виклику `openContext(new NextContext())` спочатку виконується конструктор нового контексту, і лише потім фреймворк знищує попередній. Відписка в деструкторі призведе до двох проблем:

1. Якщо `NextContext` підписався на клавіатуру у своєму конструкторі, деструктор старого контексту одразу ж затре його підписку та вимкне клавіатуру.
2. Пам'ять, зайнята стеком USB Host, не буде звільнена **до** виділення пам'яті під `NextContext`, що може спричинити нестачу RAM при відкритті ресурсомістких контекстів.
:::

Залежно від того, чи потрібна клавіатура в наступному контексті, можливі два сценарії переходу:

1. **Перехід у контекст без клавіатури (або з високим споживанням RAM).**
Відписуйтеся безпосередньо перед створенням нового контексту. Якщо вибір контексту залежить від умови, використовуйте відкладене створення через фабрику:

```cpp
void MenuContext::ok()
{
  uint16_t id = _menu->getCurrItemID();
  _last_sel_item_pos = _menu->getCurrFocusPos();

  using ContextFactory = IContext* (*)();
  ContextFactory factory{nullptr};

  switch (id)
  {
    case ID_ITEM_FILES:
      factory = []() -> IContext* { return new FilesContext(); };
      break;
    case ID_ITEM_MP3:
      factory = []() -> IContext* { return new Mp3Context(); };
      break;
    case ID_ITEM_GAMES:
      factory = []() -> IContext* { return new GameListContext(); };
      break;
    default:
      log_e("Невідомий ідентифікатор контексту: %u", id);
      break;
  }

  if (factory)
  {
#if defined(KEYBOARD_SUPPORT)
    // Спочатку відписуємось від усіх подій, щоб звільнити ресурси USB Host до створення нового контексту
    _input.onKeyPressed(nullptr, nullptr);
    _input.onKeyReleased(nullptr, nullptr);
#endif
    openContext(factory());
  }
}
```

2. **Перехід між двома контекстами, які обидва використовують клавіатуру.**
Якщо новому контексту також потрібна клавіатура і немає жорсткого дефіциту RAM на момент його створення, попередньо вимикати USB Host не обов'язково. Коли конструктор нового контексту викличе `_input.onKeyPressed(...)`, старий обробник заміниться на новий **без перезапуску USB Host**.

::: {warning}
**Обережно з «завислими» обробниками при безшовному переході:** якщо попередній контекст підписувався на обидві події (`onKeyPressed` і `onKeyReleased`), а новий перевизначає лише `onKeyPressed`, то обробник `onKeyReleased` залишиться вказувати на вже знищений попередній контекст (dangling pointer). Тому перед переходом (або в конструкторі нового контексту) обов'язково скидайте в `nullptr` ті події, які новий контекст не перевизначає.
:::
