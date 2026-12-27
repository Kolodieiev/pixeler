### Аналоговий мікрофон (`microphone/`)

Клас `pixeler::AnalogMicrophone` (`#include "lib/microphone/AnalogMicrophone.h"`) виконує безперервне захоплення аудіо з аналогового мікрофона через драйвер ESP-IDF `adc_continuous` із DMA-буфером та фоновою задачею FreeRTOS.

Об'єкт не підтримує копіювання та переміщення; деструктор автоматично викликає `deinit()`.

#### Ініціалізація та налаштування АЦП

```cpp
bool init(adc_unit_t adc_unit,
          adc_channel_t adc_chann,
          int16_t* out_samps_buff,
          uint32_t buff_size,
          uint32_t sample_rate = 16000);
```

* `adc_unit` — модуль АЦП (`ADC_UNIT_1` або `ADC_UNIT_2`; на рівні ESP-IDF для безперервного режиму зазвичай використовується `ADC_UNIT_1`). На чипах, відмінних від ESP32-P4, `init()` повертає `false`, якщо передано `ADC_UNIT_2` при увімкненому Wi-Fi (`_wifi.isEnabled()`).
* `adc_chann` — номер **каналу АЦП** (`adc_channel_t`), а не номер GPIO (відповідність пінів і каналів залежить від конкретної моделі ESP32).
* `out_samps_buff` — зовнішній буфер `int16_t`, куди фонова задача записує оброблені семпли. Буфер має існувати протягом усього часу роботи мікрофона до виклику `deinit()`.
* `buff_size` — кількість семплів (`int16_t`) у `out_samps_buff`.
* `sample_rate` — частота дискретизації в Гц (за замовчуванням `16000`).

Повторний виклик `init()` для вже ініціалізованого екземпляра одразу повертає `true`.

::: {warning}
Передача `out_samps_buff == nullptr` або `buff_size == 0` вважається критичною помилкою: метод записує повідомлення в журнал (`log_e`) і перезавантажує контролер через `esp_restart()`.
:::

Під час `init()` драйвер:
* виділяє DMA-буфер у внутрішній RAM (`MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`) розміром `max(buff_size * SOC_ADC_DIGI_RESULT_BYTES * 2, 512)` байтів (розмір кадру перетворення `conv_frame_size = 256` байтів);
* налаштовує атенюацію `ADC_ATTEN_DB_12` (або `ADC_ATTEN_DB_0`, якщо `SOC_ADC_ATTEN_NUM <= 1`) і максимальну розрядність `SOC_ADC_DIGI_MAX_BITWIDTH`;
* вибирає формат `ADC_DIGI_OUTPUT_FORMAT_TYPE1` для ESP32 / ESP32-S2 і `ADC_DIGI_OUTPUT_FORMAT_TYPE2` для інших чипів;
* на `ESP32-S31` додатково ініціалізує калібрування АЦП (`adc_cali_create_scheme_curve_fitting` або `line_fitting`);
* реєструє ISR-колбек завершення перетворення (`on_conv_done`), який пробуджує фонову задачу FreeRTOS `AnalogMicroTask` (стек `4096` байтів, пріоритет `5`), та запускає `adc_continuous_start()`.

У разі будь-якої помилки ініціалізації (`DMA`, конфігурації АЦП, калібрування, створення задачі чи запуску) метод автоматично звільняє виділені ресурси через `deinit()` і повертає `false`.

#### Обробка семплів та API

* `isDataFull() const` — повертає `true`, коли фонова задача заповнила весь буфер `out_samps_buff` (`_frame_index >= _buff_size`). Поки буфер заповнений, нові семпли з АЦП не перезаписують його.
* `resetFrameIndex()` — скидає внутрішній індекс запису в `0`, дозволяючи фоновій задачі заповнити буфер новою порцією семплів.
* `setGain(uint8_t gain)` — встановлює програмний множник підсилення (за замовчуванням `1`). Не змінює апаратних налаштувань АЦП:
  * на ESP32 / ESP32-S2 / ESP32-S3 / ESP32-P4 кожен семпл обчислюється як `(adc_raw - 2048) * gain` із насиченням у межах `[INT16_MIN, INT16_MAX]`;
  * на `ESP32-S31` дані розбираються через `adc_continuous_parse_data()`, переводяться калібруванням у мілівольти (`voltage_mv`) і множаться на `gain` із насиченням у межах `[INT16_MIN, INT16_MAX]`.
* `deinit()` — зупиняє `adc_continuous`, видаляє фонову задачу `AnalogMicroTask`, деініціалізує АЦП (та калібрування на `ESP32-S31`), звільняє DMA-буфер і скидає індекс буфера. Повторний виклик безпечний.

::: {important}
Обробляйте дані з `out_samps_buff` лише після того, як `isDataFull()` повернув `true`, і викликайте `resetFrameIndex()` вже після завершення читання буфера, щоб уникнути одночасного читання й перезапису даних фоновою задачею.
:::

#### Приклад використання

```cpp
#include "lib/microphone/AnalogMicrophone.h"

static constexpr uint32_t SAMPLE_BUFF_SIZE = 512;
int16_t mic_buffer[SAMPLE_BUFF_SIZE]{};
pixeler::AnalogMicrophone mic;

void setup()
{
  Serial.begin(115200);

  // ADC_UNIT_1, канал залежить від конкретного GPIO вашої плати
  if (!mic.init(ADC_UNIT_1, ADC_CHANNEL_0, mic_buffer, SAMPLE_BUFF_SIZE, 16000))
  {
    Serial.println("Не вдалося ініціалізувати аналоговий мікрофон");
    return;
  }

  mic.setGain(2);
}

void loop()
{
  if (mic.isDataFull())
  {
    // Обробіть SAMPLE_BUFF_SIZE семплів у mic_buffer (наприклад, розрахунок рівня або передача в буфер)
    int32_t peak = 0;
    for (uint32_t i = 0; i < SAMPLE_BUFF_SIZE; ++i)
    {
      const int32_t v = mic_buffer[i] < 0 ? -mic_buffer[i] : mic_buffer[i];
      if (v > peak)
        peak = v;
    }

    Serial.printf("Піковий рівень: %ld\n", static_cast<long>(peak));

    // Дозволяємо фоновій задачі записати наступний блок семплів
    mic.resetFrameIndex();
  }

  delay(5);
}
```
