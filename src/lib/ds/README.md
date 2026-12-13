# Годинники DS1307 і DS3231

Окрема документація: [DS3231](DS3231/README.md), [DS3231Alarm](DS3231/DS3231Alarm.md), [DS1307](DS1307/README.md), [IRtc і RtcDateTime](IRtc.md).

Бібліотека працює з годинниками реального часу DS1307 і DS3231 через спільну шину `pixeler::_i2c`. Обидва класи реалізують інтерфейс `pixeler::IRtc` і використовують структуру `pixeler::RtcDateTime`.

## Підключення

- Піни SDA і SCL задаються в `i2c_config.h`. Метод `begin()` ініціалізує шину за потреби та перевіряє наявність пристрою.
- Обидві мікросхеми мають адресу I2C `0x68`, тому без додаткового розділення шин їх не можна адресувати окремо на одній шині.
- DS1307 потребує зовнішнього кварцу 32,768 кГц, живлення 4,5–5,5 В і частоти I2C не більше 100 кГц. Перевірте сумісність рівнів SDA/SCL із контролером; за потреби використовуйте перетворювач рівнів.
- DS3231 має вбудований кварц і підтримує I2C до 400 кГц. Частота спільної шини має відповідати найповільнішому підключеному пристрою.
- Для збереження часу без основного живлення підключіть резервне живлення відповідно до схеми модуля та специфікації мікросхеми.

`begin()` не встановлює дату й час і не змінює налаштування генератора. Якщо шину вже ініціалізовано, він використовує її поточні налаштування; бібліотека не перевіряє її частоту.

Операції, які зчитують і змінюють регістр, утримують блокування спільної шини до завершення запису. Це захищає їх від паралельних операцій через `pixeler::_i2c`, але не від прямого доступу до `Wire` або іншого контролера на шині.

## Дата й час

Поля `RtcDateTime`: `year`, `month`, `day_of_month`, `hour`, `minute`, `second`. Години задаються у 24-годинному форматі. День тижня під час запису обчислюється автоматично.

Методи `getDateTime()` і `setDateTime()` повертають `true` при успіху. Неправильні значення дати або помилка I2C дають `false`. При невдалому читанні вихідна структура не змінюється.

- DS1307 підтримує роки **2000–2099**.
- DS3231 підтримує запис років **2000–2199** із бітом століття; автоматичну корекцію високосного року мікросхемою гарантовано до 2100 року.
- `RtcDateTime::dayOfWeek()` повертає 0 для понеділка і 6 для неділі. Метод `DS3231::dayOfWeek()` використовує іншу нумерацію: 1 для понеділка і 7 для неділі.

Не встановлюйте час безумовно під час кожного запуску: це перезапише час, збережений годинником.

## DS3231

Приклад перевіряє прапорець зупинки генератора й встановлює початковий час лише за потреби. Замініть дату й час у прикладі актуальними значеннями з надійного джерела.

```cpp
#include "lib/ds/DS3231/DS3231.h"

bool initClock(pixeler::DS3231& rtc)
{
  if (!rtc.begin())
    return false;

  // Дозволяє генератору працювати від резервного живлення.
  if (!rtc.enable())
    return false;

  bool valid = false;
  if (!rtc.isDateTimeValid(valid))
    return false;

  if (!valid)
  {
    pixeler::RtcDateTime initial{};
    initial.year = 2026;
    initial.month = 12;
    initial.day_of_month = 5;
    initial.hour = 12;
    initial.minute = 30;
    initial.second = 0;

    if (!rtc.setDateTime(initial))
      return false;
  }

  return true;
}

bool readClock(pixeler::DS3231& rtc)
{
  pixeler::RtcDateTime now{};
  float temperature = 0.0f;
  if (!rtc.getDateTime(now) || !rtc.getTemperature(temperature))
    return false;

  Serial.printf("%04u-%02u-%02u %02u:%02u:%02u, ",
                static_cast<unsigned>(now.year), static_cast<unsigned>(now.month),
                static_cast<unsigned>(now.day_of_month), static_cast<unsigned>(now.hour),
                static_cast<unsigned>(now.minute), static_cast<unsigned>(now.second));
  Serial.print(temperature, 2);
  Serial.println(" C");
  return true;
}
```

`isDateTimeValid()` зчитує прапорець OSF: `valid == false` означає, що генератор міг зупинятися і час потрібно перевірити. Успішне читання дати саме по собі не гарантує її достовірності. `setDateTime()` записує дату окремо від скидання OSF: якщо другий запис не вдасться, метод поверне `false`, хоча дата вже могла змінитися.

`enable()` і `disable()` керують бітом EOSC, тобто роботою генератора **від резервного живлення**. За наявності VCC генератор працює незалежно від EOSC. Стан біта можна прочитати через `isBatteryOscillatorEnabled()`.

### Будильник 2

`DS3231Alarm` налаштовує щоденний будильник за годиною і хвилиною. Підключіть `INT/SQW` із відповідним підтягувальним резистором згідно зі схемою модуля.

```cpp
#include "lib/ds/DS3231/DS3231Alarm.h"

bool configureAlarm(pixeler::DS3231Alarm& alarm)
{
  const pixeler::DS3231AlarmTime time{7, 30};
  if (!alarm.setAlarmData(time) || !alarm.procAlarm())
    return false;

  // false: не вмикати BBSQW для роботи виходу від резервного живлення.
  return alarm.enable(false);
}

bool checkAlarm(pixeler::DS3231Alarm& alarm, bool& triggered)
{
  if (!alarm.isAlarmed(triggered))
    return false;
  if (triggered && !alarm.procAlarm())
    return false;
  return true;
}
```

Перед налаштуванням будильника ініціалізуйте годинник через `begin()`. Прапорець спрацювання залишається встановленим до `procAlarm()`; цей метод скидає лише прапорець будильника 2. `disable()` вимикає його переривання, але не скидає прапорець. Аргумент `enable()` керує бітом BBSQW; враховуйте особливості конкретної версії мікросхеми та живлення виходу.

## DS1307

Приклад початкового налаштування **навмисно записує час**. Викликайте його лише тоді, коли потрібно встановити або скоригувати годинник.

```cpp
#include "lib/ds/DS1307/DS1307.h"

bool setInitialTime(pixeler::DS1307& rtc)
{
  if (!rtc.begin())
    return false;

  pixeler::RtcDateTime initial{};
  initial.year = 2026;
  initial.month = 12;
  initial.day_of_month = 5;
  initial.hour = 12;
  initial.minute = 30;
  initial.second = 0;

  if (!rtc.setDateTime(initial) || !rtc.setRunning(true))
    return false;

  return rtc.setOutput(pixeler::DS1307::OUTPUT_1_HZ);
}
```

`setDateTime()` зберігає поточний стан біта зупинки генератора: для запуску зупиненого годинника викличте `setRunning(true)`. `isRunning()` читає стан цього біта, але не підтверджує точність або достовірність часу. DS1307 не має прапорця OSF, аналогічного DS3231.

Вихід `SQW/OUT` також можна встановити в `OUTPUT_LOW`, `OUTPUT_HIGH`, `OUTPUT_4096_HZ`, `OUTPUT_8192_HZ` або `OUTPUT_32768_HZ`. Вихід потребує відповідного підтягування згідно зі схемою та специфікацією.

### Пам'ять DS1307

`writeRam(offset, data, size)` і `readRam(offset, data, size)` працюють із 56 байтами пам'яті, починаючи зі зміщення 0. Межі перевіряються бібліотекою; пам'ять зберігається за наявності відповідного живлення. Операція може повернути `false`, якщо буфер I2C замалий: для запису потрібен простір для даних і одного байта адреси регістра.

```cpp
bool saveAndRead(pixeler::DS1307& rtc)
{
  const uint8_t saved[] = {1, 2, 3};
  uint8_t loaded[sizeof(saved)]{};

  if (!rtc.writeRam(0, saved, sizeof(saved)))
    return false;
  return rtc.readRam(0, loaded, sizeof(loaded));
}
```

## Спільний інтерфейс

Код, якому потрібні тільки ініціалізація, перевірка з'єднання та робота з датою і часом, може приймати `pixeler::IRtc&`. Специфічні можливості — генератор DS1307, температура й будильник DS3231 — доступні через відповідні конкретні класи.
