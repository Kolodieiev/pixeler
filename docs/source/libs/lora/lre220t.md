### `LRE220T` — Ebyte E220-400T

`pixeler::LRE220T` (`#include "lib/lora/LRE220T.h"`) керує UART-модулем E220-400T на LLCC68. Успадковує [`ILoRa`](ilora.md) та [`ILoRaUart`](ilora_uart.md).

#### Параметри

| Параметр | Значення в драйвері |
| :--- | :--- |
| Канал | `0…83`; частота `410,125 + канал` МГц. Канал 23 за замовчуванням — `433,125 МГц`. |
| Швидкість в ефірі | Пресети від `2,4` до `62,5` кбіт/с; за замовчуванням `9,6`. |
| Максимальний payload | `196` байтів із фреймінгом; `200` без нього. |
| Потужність | Чотири рівні `TR_POWER_MAX…TR_POWER_LOW`; фактичні дБм залежать від версії модуля. |
| Ключ / LBT | Ключ `0`, LBT вимкнено за замовчуванням. |

* `setCryptKey(uint16_t key)` задає 16-бітний апаратний ключ; `0` — стандартне значення без ключа. Сторони мають використовувати однаковий ключ. Не покладайтеся на нього як на сучасний криптографічний захист: ключ короткий, а автентифікація на рівні цього API відсутня. Регістри ключа доступні лише для запису, тому драйвер не може перевірити його зчитуванням після запису.
* `setLbtEnabled(true)` вмикає Listen-Before-Talk: модуль перевіряє зайнятість каналу перед передачею, що може збільшувати затримку та джитер; `false` вимикає цю поведінку. Обидві зміни локальні до `applySettings()`.
* При застосуванні драйвер також встановлює адресу `0`, прозору передачу, UART 115200 8N1, підпакет 200 байтів і вимикає додавання RSSI-байта. Попередні значення цих регістрів перезаписуються. Програмні `getLastRssi()` / `getLastSnr()` для UART не вимірюють сигнал.

#### Приклад

Замініть GPIO відповідно до плати; підключіть антену перед передачею:

```cpp
#include "lib/lora/LRE220T.h"

using namespace pixeler;

UartPinConfig pins;
LRE220T* radio = nullptr;

void setup()
{
  pins.serial = &Serial1;
  pins.pin_rx = 16;
  pins.pin_tx = 17;
  pins.pin_m0 = 25;
  pins.pin_m1 = 26;
  pins.pin_aux = 27;
  static LRE220T module(pins);
  radio = &module;

  if (!radio->init())
    return;
  radio->setChannel(23);
  radio->setAirDataRate(ILoRa::AIR_DATA_RATE_9_6K);
  radio->setCryptKey(0);
  radio->setLbtEnabled(false);
  if (!radio->applySettings())
    return;
  radio->setMode(ILoRa::MODE_NORMAL);
}

void loop()
{
  if (!radio || !radio->isInited() || radio->getMode() != ILoRa::MODE_NORMAL)
    return;
  uint8_t data[196];
  if (radio->packetAvailable())
  {
    const uint8_t len = radio->readPacket(data, sizeof(data));
    if (len > 0)
    {
      // Обробити пакет
    }
  }
}
```

Для передачі в нормальному режимі: `const uint8_t msg[] = {1, 2};` і `if (!radio->sendPacket(msg, sizeof(msg))) { /* обробити помилку */ }`.
