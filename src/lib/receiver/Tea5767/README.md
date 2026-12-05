# TEA5767

Драйвер FM-приймача TEA5767. Для обміну використовується `pixeler::_i2c` із `src/bus/I2C_Bus.h`.

## Особливості

- 7-бітна адреса I²C — `0x60`. Драйвер передає та отримує по п'ять байтів за транзакцію.
- `begin(clock, frequency_khz)` ініціалізує I²C та записує початкову частоту. За замовчуванням це 87 500 кГц. Значення `Clock` має відповідати опорному генератору модуля: 32 768 Гц, 13 МГц або 6,5 МГц.
- `begin()` і `tune()` приймають частоту в кГц у межах 76 000–108 000. Реальна частота може трохи відрізнятися через округлення PLL. Налаштування `japan_band` впливає на діапазон апаратного пошуку; допустимий робочий діапазон також залежить від модуля.
- `search(upwards, level)` запускає апаратний пошук від поточної частоти. Напрямок задається параметром `upwards`, поріг сигналу — `SEARCH_LOW`, `SEARCH_MID` або `SEARCH_HIGH`. Метод не очікує завершення: опитуйте `readStatus()` до `ready == true`, обмежуючи час очікування в застосунку. `band_limit` означає досягнення межі діапазону.
- Після завершення пошуку або для його скасування викличте `stopSearch()`: метод зчитує поточну частоту та вимикає режим пошуку. Не змінюйте налаштування і не запускайте інші операції під час активного пошуку.
- `Status::frequency_khz` — частота, обчислена з поточного PLL; `signal_level` — сирий 4-бітний рівень сигналу 0–15; `if_counter` — сире значення лічильника проміжної частоти; `stereo` — ознака стереоприйому.
- TEA5767 не декодує RDS і не має вбудованого регулювання гучності через цей драйвер. Налаштування `mute`, `mute_left` і `mute_right` приглушують вихід; для регулювання гучності потрібен зовнішній аудіотракт.
- Після невдалого запису стан пристрою невідомий: повторно викличте `begin()`. Невдале читання можна повторити. Не керуйте тією самою мікросхемою паралельно поза драйвером; доступ до екземпляра з кількох задач потрібно синхронізувати зовні.
- Перевірте живлення, рівні I²C, антену та підключення аудіовиходів відповідно до конкретного модуля.

## Налаштування

Передайте `Settings` у `configure()`. Метод застосовує весь набір полів, тому для наступних змін зберігайте об'єкт налаштувань у застосунку.

| Поле | Призначення |
| --- | --- |
| `mute` | Приглушення обох каналів |
| `mono` | Примусовий монорежим |
| `mute_right`, `mute_left` | Приглушення окремого каналу |
| `standby` | Режим очікування |
| `japan_band` | Вибір японського діапазону пошуку |
| `high_side_injection` | Вибір верхньої інжекції гетеродина |
| `soft_mute` | Плавне приглушення слабкого сигналу |
| `high_cut` | Зниження високочастотного шуму |
| `stereo_noise_cancelling` | Зменшення шуму стереосигналу |
| `de_emphasis_75us` | 75 мкс замість 50 мкс |
| `port1`, `port2` | Керування відповідними портами мікросхеми |
| `search_indicator` | Використання індикації пошуку |

Значення за замовчуванням наведено в `Tea5767::Settings`. Зокрема, після ініціалізації використовується верхня інжекція, а `soft_mute`, `high_cut` і `stereo_noise_cancelling` увімкнені.

## Приклад

```cpp
#include "lib/receiver/Tea5767/Tea5767.h"

pixeler::Tea5767 radio;

bool waitForSearch(pixeler::Tea5767::Status& status, uint32_t timeout_ms)
{
  const uint32_t start = millis();
  while (millis() - start < timeout_ms)
  {
    if (!radio.readStatus(status))
      return false;
    if (status.ready)
      return true;
    delay(10);
  }
  return false;
}

void setup()
{
  Serial.begin(115200);

  if (!radio.begin(pixeler::Tea5767::CLOCK_32768_HZ, 99500))
  {
    Serial.println("Не вдалося запустити приймач");
    return;
  }

  pixeler::Tea5767::Settings settings;
  settings.de_emphasis_75us = false;
  if (!radio.configure(settings))
  {
    Serial.println("Не вдалося застосувати налаштування");
    return;
  }

  delay(100);
  if (!radio.search(true, pixeler::Tea5767::SEARCH_MID))
  {
    Serial.println("Не вдалося запустити пошук");
    return;
  }

  pixeler::Tea5767::Status status;
  const bool completed = waitForSearch(status, 15000);
  if (!radio.stopSearch())
  {
    Serial.println("Не вдалося зупинити пошук");
    return;
  }
  if (!completed)
  {
    Serial.println("Помилка читання або тайм-аут пошуку");
    return;
  }
  if (status.band_limit)
  {
    Serial.println("Досягнуто межі діапазону");
    return;
  }

  Serial.printf("Частота: %lu кГц, сигнал: %u, стерео: %s\n",
                static_cast<unsigned long>(status.frequency_khz),
                static_cast<unsigned int>(status.signal_level),
                status.stereo ? "так" : "ні");
}

void loop()
{
}
```
