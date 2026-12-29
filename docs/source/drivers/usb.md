### Драйвер USB (`src/driver/usb/`)

Підсистема USB у Pixeler забезпечує роботу з апаратним контролером **USB-OTG** у двох взаємовиключних режимах:

* **USB Host (`UsbHostCore`)** — підключення зовнішньої периферії до мікроконтролера: HID-клавіатур, HID-мишей, USB-хабів та флешнакопичувачів (USB Mass Storage) із монтуванням у FATFS/VFS.
* **USB Device (`UsbMscDevice`)** — режим **USB-кардрідера**, у якому SD-карта пристрою відкривається на ПК як знімний диск.

::: {important}
**Вимоги до мікроконтролера:** класичний **ESP32** не має апаратного контролера USB-OTG, тому увесь код USB-драйверів і менеджера вимкнено при `CONFIG_IDF_TARGET_ESP32`. Підтримуються чипи з USB-OTG, зокрема **ESP32-S3** та **ESP32-P4**.
:::

<br>

#### Архітектура підсистеми

У типовому коді прошивки керування USB здійснюється через глобальний потокобезпечний менеджер **`_usb`** (`pixeler::UsbManager` із `src/manager/UsbManager.h`), який координує низькорівневі драйвери в `src/driver/usb/`, файловий менеджер `_fs` та спільний USB PHY:

```mermaid
flowchart TD
    App["Контекст / Input (_input)"] --> Mgr["UsbManager (_usb)"]
    Mgr -->|"Mode::HOST"| Host["UsbHostCore<br/>(src/driver/usb/host/)"]
    Mgr -->|"Mode::CARD_READER"| Dev["UsbMscDevice<br/>(src/driver/usb/device/)"]
    Host --> Hid["HID: Клавіатура / Миша<br/>(UsbHidReport + keymap)"]
    Host --> MscH["MSC Host: SCSI + FatFs<br/>(FileManager::USB_MOUNTPOINT)"]
    Dev --> Tiny["TinyMscStack<br/>(Блочний доступ до SD у _fs)"]
```

##### Структура файлів `src/driver/usb/`

| Файл | Призначення |
| :--- | :--- |
| `UsbTypes.h` | Спільні типи даних, переліки (`UsbKeyboardLayout`, `UsbHostPort`), структури подій (`UsbKeyboardEvent`, `UsbMouseEvent`, `UsbDeviceInfo`, `UsbMscBlockInfo`) та псевдоніми зворотної сумісності. |
| `host/UsbHostCore.{h,cpp}` | Ядро USB Host поверх ESP-IDF `usb_host`: керування задачами, хабами, переліком пристроїв і кінцевих точок. |
| `host/UsbHostHid.cpp` | Підтримка HID-пристроїв (boot-клавіатура та boot-миша), надсилання `SET_REPORT` і керування LED-індикаторами клавіатури. |
| `host/UsbHostMsc.cpp` | Підтримка USB Mass Storage Host (Bulk-Only Transport, SCSI-команди 10/16 байт, інтеграція з FatFs `diskio` та VFS). |
| `host/UsbHidReport.{h,cpp}` | Парсинг boot-репортів клавіатури й миші, мапінг HID keycode у Unicode/UTF-8. |
| `host/keymap/keymap_en_us.h`, `keymap_uk_ua.h` | Таблиці символів для розкладок `EN_US` та `UK_UA`. |
| `device/UsbMscDevice.{h,cpp}` | Драйвер USB Mass Storage Device (кардрідер) поверх `TinyMscStack` з абстрактним блочним інтерфейсом. |

::: {tip}
**Збереження гарячої прошивки (USB-Serial/JTAG):** на чипах зі спільним внутрішнім USB PHY (наприклад, ESP32-S3) `UsbManager` автоматично забирає PHY у USB-Serial/JTAG лише на час активної роботи USB Host або кардрідера. Щойно всі споживачі USB зупиняються (`Mode::OFF`), PHY повертається контролеру USB-Serial/JTAG, тому пристрій знову доступний для прошивки та монітора порту без апаратного скидання.
:::

<br>

#### Робота через `UsbManager` (`_usb`)

Поточний стан контролера можна перевірити методом `_usb.getMode()`, який повертає одне зі значень `UsbManager::Mode`: `OFF`, `HOST` або `CARD_READER`.

##### 1. USB-накопичувачі (MSC Host)

Режим MSC Host дозволяє підключати зовнішні USB-флешки та працювати з ними через файлову систему (монтування виконується у точку `FileManager::USB_MOUNTPOINT`, за замовчуванням `"/usb"`). MSC Host може працювати **одночасно** з USB-клавіатурою (наприклад, через USB-хаб), оскільки обидва використовують спільний екземпляр `UsbHostCore`.

```cpp
// Запустити USB Host для накопичувачів (якщо флешка вже підключена — одразу змонтує її)
if (_usb.enableMscHost())
{
  if (_usb.isMscDeviceConnected() && !_usb.isMscMounted())
    _usb.mountMsc();
}

// Перевірка стану
bool enabled = _usb.isMscHostEnabled();
bool plugged = _usb.isMscDeviceConnected();
bool mounted = _usb.isMscMounted();

// Безпечне відмонтування без вимкнення USB Host
_usb.unmountMsc();

// Повне вимкнення MSC Host (якщо клавіатура не активна — зупинить USB Host і поверне PHY)
_usb.disableMscHost();
```

##### 2. Режим USB-кардрідера (`CARD_READER`)

У режимі кардрідера SD-карта переводиться в ексклюзивний блочний режим (`_fs.acquireRawBlockAccess()`), частота процесора тимчасово підвищується до `MAX_CPU_FREQ_MHZ`, а пристрій визначається на ПК як USB Mass Storage накопичувач.

Якщо перед цим був активний USB Host, `startCardReader()` автоматично зупинить його, а `stopCardReader()` відновить USB Host (якщо була підписана клавіатура) або поверне USB-Serial/JTAG PHY, відновить частоту CPU та знову змонтує SD-карту у `_fs`.

```cpp
// Перевести пристрій у режим кардрідера
if (_usb.startCardReader())
{
  // Під час роботи можна відстежувати стан підключення до ПК
  bool connected = _usb.isCardReaderConnected(); // USB-шина активна (не в suspend)
  bool ejected   = _usb.isCardReaderEjected();   // ПК виконав безпечне вилучення (eject)

  // Перевірка прапора некоректного відмонтування FAT32 (dirty bit)
  bool dirty = _usb.isCardReaderVolumeDirty();
  if (ejected)
    dirty = _usb.refreshCardReaderVolumeDirty();
}

// Вийти з режиму кардрідера та повернути SD-карту прошивці
_usb.stopCardReader();
```

::: {warning}
Поки активний режим `CARD_READER`, звичайний файловий доступ до SD-карти через `_fs` недоступний, а запуск USB Host (`attachKeyboard()` / `enableMscHost()`) повертатиме `false`.
:::

##### 3. USB-клавіатура через `_usb` або `_input`

Для більшості контекстів зручніше користуватися високорівневим API `_input.onKeyPressed()` / `_input.onKeyReleased()` (див. [Драйвер вводу](input.md)), який під капотом автоматично викликає `_usb.attachKeyboard()` та `_usb.detachKeyboard()`. За потреби працювати з подіями напряму через `_usb`:

```cpp
_usb.setKeyboardLayout(pixeler::USB_KEYBOARD_LAYOUT_UK_UA);
_usb.attachKeyboard([](const pixeler::UsbKeyboardEvent& ev, void* arg)
{
  if (ev.pressed && ev.utf8[0] != '\0')
    log_i("Символ: %s (keycode=0x%02X)", ev.utf8, ev.keycode);
}, this);

// Після завершення роботи:
_usb.detachKeyboard();
```

<br>

#### Низькорівневі драйвери (`src/driver/usb/`)

Якщо потрібен прямий доступ до можливостей USB, які не винесені в `UsbManager` (наприклад, **USB-миша**, керування LED клавіатури, прямі блочні операції SCSI або власний `BlockDevice` для кардрідера), можна використовувати класи `UsbHostCore` та `UsbMscDevice` напряму (за умови, що `_usb` перебуває в режимі `OFF`).

##### `UsbHostCore`

Підтримує до `MAX_DEVICES = 4` одночасно підключених пристроїв (зокрема через USB-хаби), `MAX_INTERFACES = 4` інтерфейси на пристрій і `MAX_ENDPOINTS = 6` активних кінцевих точок.

**Конфігурація запуску (`UsbHostConfig`):**

```cpp
pixeler::UsbHostConfig cfg;
cfg.task_stack_size = 4096;                 // Стек задачі USB Host (байт)
cfg.task_priority = 5;                      // Пріоритет FreeRTOS
cfg.task_core = tskNO_AFFINITY;             // Ядро процесора
cfg.port = pixeler::USB_HOST_PORT_DEFAULT;  // Для ESP32-P4: DEFAULT / HIGH_SPEED / FULL_SPEED
```

На **ESP32-P4** поле `port` дозволяє явно вибрати контролер: `USB_HOST_PORT_HIGH_SPEED` (`BIT0`) або `USB_HOST_PORT_FULL_SPEED` (`BIT1`). На інших чипах параметр ігнорується.

**Основні групи методів `UsbHostCore`:**

| Група | Методи |
| :--- | :--- |
| **Життєвий цикл** | `begin(config)`, `end()`, `isReady()`, `lastError()`, `lastErrorName()` |
| **Події та колбеки** | `onDeviceConnected()`, `onDeviceDisconnected()`, `onKeyboard()`, `onMouse()`, `onMscUnmounted()` |
| **HID (клавіатура / миша)** | `setKeyboardLayout()`, `getKeyboardLayout()`, `setKeyboardLeds(num, caps, scroll, addr)`, `sendHidReport(...)` |
| **MSC (блочний рівень SCSI)** | `mscReady()`, `mscWaitReady()`, `mscGetBlockDeviceInfo()`, `mscReadBlocks()`, `mscWriteBlocks()`, `mscSynchronizeCache()` |
| **MSC (файлова система FatFs)** | `mscMount(base_path, addr, lun, max_files, timeout_ms)`, `mscUnmount(base_path)`, `mscMounted(base_path)` |

**Структури подій HID (`UsbTypes.h`):**

* `UsbKeyboardEvent` (успадковує `UsbHidReportData`: `vid`, `pid`, `manufacturer`, `product`, `serial`, `raw_data`, `report_data`):
  * `keycode` — HID-код клавіші;
  * `modifiers` — бітова маска модифікаторів (Ctrl, Shift, Alt, GUI);
  * `unicode` — кодпоінт UTF-16/UCS-2 (`0` для недрукованих клавіш);
  * `utf8[4]` — нуль-термінований рядок UTF-8 (підтримує кирилицю для `USB_KEYBOARD_LAYOUT_UK_UA`);
  * `ascii` — ASCII-код для базових символів;
  * `pressed` / `released` — тип події;
  * `num_lock`, `caps_lock`, `scroll_lock` — поточний стан індикаторів.
* `UsbMouseEvent` (успадковує `UsbHidReportData`):
  * `x`, `y`, `wheel` — відносні зміщення за поточний репорт;
  * `buttons`, `previous_buttons` — поточна й попередня бітові маски кнопок;
  * `moved`, `buttons_changed` — прапори змін.

Для зворотної сумісності зі старим кодом у `UsbTypes.h` також збережено псевдоніми `EspUsbHostKeyboardEvent`, `EspUsbHostMouseEvent`, `EspUsbHostDeviceInfo`, `EspUsbHostKeyboardLayout`, а також константи `ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US` і `ESP_USB_HOST_KEYBOARD_LAYOUT_UK_UA`.

<br>

##### `UsbMscDevice`

Клас реалізує USB Mass Storage Device поверх `TinyMscStack` і не прив'язаний жорстко до SD-карти — він працює з будь-яким блочним сховищем через структуру `UsbMscDevice::BlockDevice`:

```cpp
pixeler::UsbMscDevice::BlockDevice dev;
dev.read_sectors  = myReadSectorsFn;   // bool (*)(uint32_t lba, uint8_t* buf, uint32_t count, void* ctx)
dev.write_sectors = myWriteSectorsFn;  // bool (*)(uint32_t lba, const uint8_t* buf, uint32_t count, void* ctx)
dev.ctx           = myContextPtr;
dev.sector_count  = total_sectors;
dev.sector_size   = 512;
```

Драйвер запускає власну FreeRTOS-задачу `UsbMscDev` (стек 4096 байт, пріоритет 10, ядро 0), обробляє SCSI-запити хоста, перевіряє межі LBA перед викликом `read_sectors`/`write_sectors` та надає методи `begin()`, `end()`, `isRunning()`, `isHostConnected()` і `isHostEjected()`.
