### `LRE32` — Ebyte E32-433T

`pixeler::LRE32` (`#include "lib/lora/LRE32.h"`) керує UART-модулем E32-433T на SX1278. Успадковує [`ILoRa`](ilora.md) та [`ILoRaUart`](ilora_uart.md).

#### Параметри

| Параметр | Значення в драйвері |
| :--- | :--- |
| Канал | `0…31`; частота `410 + канал` МГц. Канал 23 за замовчуванням — `433 МГц`. |
| Швидкість в ефірі | Пресети від `0,3` до `19,2` кбіт/с; за замовчуванням `9,6`. |
| Максимальний payload | `54` байти з фреймінгом; `58` без нього. |
| Потужність | Чотири рівні `TR_POWER_MAX…TR_POWER_LOW`; фактичні дБм залежать від конкретної версії модуля. |
| FEC | Увімкнено за замовчуванням. |

`setFecEnabled(true)` вмикає апаратну корекцію помилок, що підвищує стійкість до завад коштом додаткового часу передачі; `false` вимикає її. Застосуйте зміну через `applySettings()` і узгодьте FEC на обох кінцях. `isFecEnabled()` повертає локальне значення.

Під час застосування драйвер також встановлює адресу `0`, прозору передачу, UART 115200 8N1 та push-pull для I/O. Значення попередньої конфігурації цих регістрів не зберігаються.

#### Приклад

Замініть номери GPIO відповідно до своєї плати і підключіть антену до початку передачі:

```cpp
#include "lib/lora/LRE32.h"

using namespace pixeler;

UartPinConfig pins;
LRE32* radio = nullptr;

void setup()
{
  pins.serial = &Serial1;
  pins.pin_rx = 16;  // MCU RX <- TXD
  pins.pin_tx = 17;  // MCU TX -> RXD
  pins.pin_m0 = 25;
  pins.pin_m1 = 26;
  pins.pin_aux = 27;
  static LRE32 module(pins);
  radio = &module;

  if (!radio->init())
    return;
  radio->setChannel(23);
  radio->setAirDataRate(ILoRa::AIR_DATA_RATE_9_6K);
  radio->setFecEnabled(true);
  if (!radio->applySettings())
    return;
  radio->setMode(ILoRa::MODE_NORMAL);
}

void loop()
{
  if (!radio || !radio->isInited() || radio->getMode() != ILoRa::MODE_NORMAL)
    return;
  uint8_t data[54];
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
