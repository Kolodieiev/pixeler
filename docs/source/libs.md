### Бібліотеки Pixeler

У каталозі `src/lib/` зібрано авторські та адаптовані під фреймворк бібліотеки. Їхня функціональність є ситуативною для різних прошивок: будь-яку папку з `src/lib/` можна вільно видалити без шкоди для ядра Pixeler.

::: {note}
Ігровий рушій (`src/lib/game/`) та віртуальна машина Lua (`src/lib/lua/`) також винесені в каталог бібліотек — вони підключаються лише в тих проєктах, де дійсно потрібні.
:::

#### Огляд доступних бібліотек

| Каталог (`src/lib/`) | Призначення | Детальніше |
| :--- | :--- | :--- |
| **`game/`** | 2D та 3D ігровий рушій, мікшер звуку (`SfxPlayer`, `Audio3D`) і мережевий мультиплеєр по Wi-Fi. | [Ігровий рушій](libs/game.md) |
| **`lua/`** | Вбудована віртуальна машина Lua 5.4.8 із доступом до GUI, SD, Wi-Fi, HTTP, I2C, UART та PWM. | [Lua](libs/lua.md) |
| **`jme/`** | Власна реалізація Java ME (MIDP) на C++ для запуску `.jar`-ігор. | [Java ME (JME)](libs/jme.md) |
| **`synth/`** | 8-голосний поліфонічний синтезатор із драм-машиною, секвенсорами, ефектами та varispeed-лупером. | [Синтезатор](libs/synth.md) |
| **`audio/`** | Аудіоплеєр (`Audio`, `AudioWorker`), декодери (MP3, AAC, FLAC, AMR, WAV) та аудіофільтри. | [Аудіо](libs/audio.md) |
| **`microphone/`** | Захоплення аудіо з аналогового мікрофона (`AnalogMicrophone`) через `adc_continuous` та DMA. | [Аналоговий мікрофон](libs/microphone.md) |
| **`visualizer/`** | 16-смуговий візуалізатор спектра (`SpectrumVisualizer`) на дисплеї та адресних стрічках NeoPixel. | [Візуалізатор спектра](libs/visualizer.md) |
| **`map/`** | Офлайн-векторні мапи PMTiles v3 (`MapGenerator`, `MapController`, `MapWidget`) та інструменти генерації з OSM. | [Офлайн-мапа](libs/map.md) |
| **`gps/`** | NMEA-приймачі `Neo6m`, `Atgm336h`, спільний інтерфейс `IGps` та фоновий сервіс `GpsService`. | [GPS-приймачі](libs/gps.md) |
| **`lora/`** | Драйвери радіомодулів Ebyte (`LRE32`, `LRE220T`, `LRE22M`) за спільним інтерфейсом `ILoRa`. | [Радіомодулі LoRa](libs/lora.md) |
| **`receiver/`** | Драйвери FM/AM/SSB радіоприймачів `RDA5807M`, `TEA5767` та `SI4732` по шині I2C. | [Радіоприймачі](libs/receiver.md) |
| **`bmp/`** | Барометричні датчики тиску й температури `BMP180` і `BMP280` (`IBmp`). | [Датчики тиску BMP180 / BMP280](libs/bmp.md) |
| **`ds18b20/`** | Цифрові датчики температури `DS18B20` на шині 1-Wire. | [Датчик температури DS18B20](libs/ds18b20.md) |
| **`rtc/`** | Годинники реального часу `DS1307` і `DS3231` (`IRtc`) та будильник `DS3231Alarm`. | [Годинники реального часу (RTC)](libs/rtc.md) |
| **`camera/`** | Обгортки камер DVP (`Ov2640`, `Ov7670`) та MIPI CSI для ESP32-P4 (`Ov5647`, `Sc2336`). | [Камери](libs/camera.md) |
| **`server/`** | Вебсервери: `HttpServer`, файловий сервер `FileServer` та незалежний сервер трансляції `CameraServer`. | [Вебсервери](libs/server.md) |

#### Додаткові адаптовані бібліотеки

Окрім великих модулів вище, у `src/lib/` також доступні компактні адаптовані драйвери:

* **`ads/1X15/`** (`Adafruit_ADS1X15.h`) — 12/16-бітні АЦП ADS1015 / ADS1115 по шині I2C.
* **`ina/219/`** (`INA219.h`) — вимірювач напруги, струму та потужності INA219 по шині I2C.
* **`neo_pixel/`** (`Adafruit_NeoPixel.h`) — керування адресними світлодіодними стрічками WS2812 / NeoPixel.
* **`qr/`** (`QR_Gen.h`) — генератор QR-кодів у буфер RGB565 (із підтримкою PSRAM) для прямого виводу на дисплей.

```{toctree}
:maxdepth: 3
:hidden:

libs/game.md
libs/lua.md
libs/jme.md
libs/synth.md
libs/audio.md
libs/microphone.md
libs/visualizer.md
libs/map.md
libs/gps.md
libs/lora.md
libs/receiver.md
libs/bmp.md
libs/ds18b20.md
libs/rtc.md
libs/camera.md
libs/server.md
```
