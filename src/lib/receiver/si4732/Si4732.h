#pragma once

#include <Arduino.h>

namespace pixeler
{
  class I2C_Bus;

  class Si4732
  {
  public:
    enum Function : uint8_t
    {
      FUNCTION_FM = 0,
      FUNCTION_AM = 1
    };

    enum Audio : uint8_t
    {
      AUDIO_ANALOG = 0x05,
      AUDIO_DIGITAL = 0x0B,
      AUDIO_DIGITAL_ALT = 0xB0,
      AUDIO_ANALOG_DIGITAL = 0xB5
    };

    enum DigitalFormat : uint8_t
    {
      DIGITAL_I2S = 0,
      DIGITAL_LEFT_JUSTIFIED = 6,
      DIGITAL_MSB_SECOND_CLOCK = 8,
      DIGITAL_MSB_FIRST_CLOCK = 12
    };

    enum DigitalBits : uint8_t
    {
      DIGITAL_16_BITS = 0,
      DIGITAL_20_BITS = 1,
      DIGITAL_24_BITS = 2,
      DIGITAL_8_BITS = 3
    };

    enum Sideband : uint8_t
    {
      SIDEBAND_LSB = 1,
      SIDEBAND_USB = 2
    };

    enum FmFilter : uint8_t
    {
      FM_FILTER_AUTO, FM_FILTER_110_KHZ, FM_FILTER_84_KHZ, FM_FILTER_60_KHZ, FM_FILTER_40_KHZ
    };

    enum AmFilter : uint8_t
    {
      AM_FILTER_6_KHZ, AM_FILTER_4_KHZ, AM_FILTER_3_KHZ, AM_FILTER_2_KHZ,
      AM_FILTER_1_KHZ, AM_FILTER_1_8_KHZ, AM_FILTER_2_5_KHZ
    };

    enum SignalMetric : uint8_t
    {
      SIGNAL_SNR,
      SIGNAL_RSSI,
      SIGNAL_MULTIPATH
    };

    struct TuneStatus
    {
      uint16_t frequency;
      uint8_t rssi;
      uint8_t snr;
      uint16_t antenna_capacitor;
      bool complete;
      bool valid;
      bool band_limit;
      bool afc_rail;
    };

    struct SignalQuality
    {
      uint8_t rssi;
      uint8_t snr;
      uint8_t stereo_blend;
      uint8_t multipath;
      int8_t frequency_offset;
      uint8_t interrupts;
      bool valid;
      bool afc_rail;
      bool soft_mute;
      bool stereo_pilot;
    };

    struct RdsStatus
    {
      uint16_t blocks[4];
      uint8_t errors[4];
      uint8_t fifo_used;
      bool synchronized;
      bool group_lost;
      bool sync_found;
      bool sync_lost;
      bool received;
      bool new_block_a;
      bool new_block_b;
    };

    struct AgcStatus
    {
      uint8_t gain_index;
      bool enabled;
    };

    /**
     * @brief Ініціалізує шину й за потреби скидає мікросхему.
     *
     * @param address Адреса I²C: 0x11 або 0x63.
     * @param reset_pin GPIO, підключений до RST, або -1 без програмного скидання.
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо шину ініціалізовано і пристрій відповідає. false - інакше.
     */
    bool begin(uint8_t address, int32_t reset_pin, I2C_Bus* bus = nullptr);

    /**
     * @brief Вмикає режим прийому.
     *
     * @param function Режим FM або AM (включно з LW і SW).
     * @param audio Режим аудіовиходу.
     * @param crystal true для кварцового резонатора, false для зовнішнього RCLK.
     * @param interrupt_output Дозволяє вихід GPO2/INT.
     * @param cts_interrupt Дозволяє переривання CTS.
     * @return true Якщо команду виконано. false - при помилці або неприпустимому налаштуванні.
     */
    bool powerUp(Function function, Audio audio, bool crystal, bool interrupt_output = false, bool cts_interrupt = false);

    /**
     * @brief Переводить приймач у режим вимкнення.
     *
     * @return true Якщо команду виконано. false - інакше.
     */
    bool powerDown();

    /**
     * @brief Запускає налаштування частоти без очікування завершення.
     *
     * @param frequency Частота: FM у одиницях 10 кГц, AM у кГц.
     * @param antenna_capacitor Ємність антени; 0 для автоматичного вибору.
     * @return true Якщо команду виконано. false - при помилці або неприпустимих параметрах.
     */
    bool tune(uint16_t frequency, uint16_t antenna_capacitor = 0);

    /**
     * @brief Запускає апаратний пошук без очікування завершення.
     *
     * @param upwards true для пошуку вгору, false для пошуку вниз.
     * @param wrap true для переходу через межу діапазону.
     * @param antenna_capacitor Ємність AM-антени; 0 для автоматичного вибору.
     * @return true Якщо команду виконано. false - при помилці або неприпустимих параметрах.
     */
    bool search(bool upwards, bool wrap, uint16_t antenna_capacitor = 0);

    /**
     * @brief Читає стан налаштування або пошуку.
     *
     * @param[out] status Прочитаний стан; частота в одиницях поточного режиму.
     * @param acknowledge true для скидання ознаки завершення.
     * @param cancel true для припинення пошуку.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool readTuneStatus(TuneStatus& status, bool acknowledge = false, bool cancel = false);

    /**
     * @brief Налаштовує межі та крок апаратного пошуку.
     *
     * @param bottom Нижня межа в одиницях поточного режиму.
     * @param top Верхня межа в одиницях поточного режиму.
     * @param spacing Крок пошуку в одиницях поточного режиму.
     * @return true Якщо всі властивості записано. false - інакше; частина записів може бути застосована.
     */
    bool configureSeek(uint16_t bottom, uint16_t top, uint16_t spacing);

    /**
     * @brief Задає пороги сигналу для пошуку.
     *
     * @param snr Мінімальний SNR у дБ.
     * @param rssi Мінімальний RSSI у дБмкВ.
     * @return true Якщо обидва пороги записано. false - інакше; перший запис може бути застосований.
     */
    bool setSeekThresholds(uint8_t snr, uint8_t rssi);

    /**
     * @brief Встановлює FM-деемфазис.
     *
     * @param use_50us true для 50 мкс, false для 75 мкс.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setFmDeemphasis(bool use_50us);

    /**
     * @brief Встановлює смугу FM-фільтра.
     *
     * @param filter Вибраний фільтр.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setFmFilter(FmFilter filter);

    /**
     * @brief Встановлює смугу AM-фільтра й придушення мережевих завад.
     *
     * @param filter Вибраний фільтр.
     * @param reject_power_line_noise Дозволяє фільтр мережевих завад.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setAmFilter(AmFilter filter, bool reject_power_line_noise);

    /**
     * @brief Встановлює максимальну похибку FM для індикатора AFC.
     *
     * @param error_khz Похибка в кГц від 0 до 255.
     * @return true Якщо значення записано. false - інакше.
     */
    bool setFmMaxTuneError(uint8_t error_khz);

    /**
     * @brief Налаштовує AM-деемфазис 50 мкс.
     *
     * @param enabled Дозволяє AM-деемфазис.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setAmDeemphasis(bool enabled);

    /**
     * @brief Задає максимальне підсилення AM AVC.
     *
     * @param gain_tenths_db Підсилення в десятих частках дБ, від 121 до 903.
     * @return true Якщо значення записано. false - інакше.
     */
    bool setAmAvcMaxGain(uint16_t gain_tenths_db);

    /**
     * @brief Задає параметри захоплення й утримання AFC для SW.
     *
     * @param pull_in Знаменник відносного діапазону захоплення.
     * @param lock_in Знаменник відносного діапазону утримання.
     * @return true Якщо обидва значення записано. false - інакше.
     */
    bool configureAmAfc(uint16_t pull_in, uint16_t lock_in);

    /**
     * @brief Задає джерела переривань GPO2/INT.
     *
     * @param sources Маска джерел і повторень за описом у README.
     * @return true Якщо маску записано. false - інакше.
     */
    bool setInterruptSources(uint16_t sources);

    /**
     * @brief Задає джерела переривань якості сигналу.
     *
     * @param sources Маска подій якості за описом у README.
     * @return true Якщо маску записано. false - інакше.
     */
    bool setSignalInterruptSources(uint8_t sources);

    /**
     * @brief Задає нижній і верхній пороги переривань якості сигналу.
     *
     * @param metric Показник SNR, RSSI або multipath (останній лише для FM).
     * @param low Нижній поріг.
     * @param high Верхній поріг.
     * @return true Якщо обидва пороги записано. false - інакше.
     */
    bool setSignalInterruptThresholds(SignalMetric metric, uint8_t low, uint8_t high);

    /**
     * @brief Задає поріг FM stereo blend для переривань.
     *
     * @param percent Поріг від 0 до 100 відсотків.
     * @param pilot_only Дозволяє переривання за наявності стереопілота; false вимикає його.
     * @return true Якщо поріг записано. false - інакше.
     */
    bool setFmBlendInterruptThreshold(uint8_t percent, bool pilot_only);

    /**
     * @brief Задає параметри переходу між моно та стерео за вибраним показником.
     *
     * @param metric Показник RSSI, SNR або multipath.
     * @param stereo Поріг повного стерео.
     * @param mono Поріг повного моно.
     * @param attack Швидкість переходу до моно, 0–32767.
     * @param release Швидкість повернення до стерео, 0–32767.
     * @return true Якщо всі властивості записано. false - інакше.
     */
    bool configureFmBlend(SignalMetric metric, uint8_t stereo, uint8_t mono, uint16_t attack, uint16_t release);

    /**
     * @brief Задає параметри FM hi-cut для зменшення високочастотного шуму.
     *
     * @param snr_high Поріг SNR початку зрізу.
     * @param snr_low Поріг SNR максимального зрізу.
     * @param multipath_start Поріг початку зрізу за multipath.
     * @param multipath_end Поріг максимального зрізу за multipath.
     * @param attack Швидкість увімкнення зрізу.
     * @param release Швидкість відновлення.
     * @param cutoff Код частоти зрізу від 0 до 7.
     * @param max_audio Код максимальної частоти аудіо від 0 до 7.
     * @return true Якщо всі властивості записано. false - інакше.
     */
    bool configureFmHiCut(uint8_t snr_high, uint8_t snr_low, uint8_t multipath_start,
                          uint8_t multipath_end, uint16_t attack, uint16_t release,
                          uint8_t cutoff, uint8_t max_audio);

    /**
     * @brief Задає нахил FM soft mute та швидкості його зміни.
     *
     * @param slope Нахил від 0 до 63.
     * @param attack Швидкість приглушення від 1 до 32767.
     * @param release Швидкість відновлення від 1 до 32767.
     * @return true Якщо всі властивості записано. false - інакше.
     */
    bool configureFmSoftMuteDynamics(uint8_t slope, uint16_t attack, uint16_t release);

    /**
     * @brief Задає швидкість і нахил AM soft mute.
     *
     * @param rate Код швидкості від 1 до 255.
     * @param slope Нахил від 1 до 5.
     * @return true Якщо обидва значення записано. false - інакше.
     */
    bool configureAmSoftMuteDynamics(uint8_t rate, uint8_t slope);

    /**
     * @brief Читає показники якості сигналу поточного режиму.
     *
     * @param[out] quality Показники сигналу; FM-специфічні поля в AM дорівнюють нулю.
     * @param acknowledge true для скидання переривань якості сигналу.
     * @return true Якщо показники прочитано. false - інакше.
     */
    bool readSignalQuality(SignalQuality& quality, bool acknowledge = false);

    /**
     * @brief Встановлює гучність аудіовиходу.
     *
     * @param volume Рівень від 0 до 63.
     * @return true Якщо рівень записано. false - інакше.
     */
    bool setVolume(uint8_t volume);

    /**
     * @brief Встановлює приглушення аудіоканалів.
     *
     * @param left Приглушити лівий канал.
     * @param right Приглушити правий канал.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setMute(bool left, bool right);

    /**
     * @brief Налаштовує максимальне плавне приглушення та його поріг SNR.
     *
     * @param attenuation Максимальне приглушення у дБ; 0 вимикає плавне приглушення.
     * @param snr_threshold Поріг SNR у дБ.
     * @return true Якщо обидві властивості записано. false - інакше; перший запис може бути застосований.
     */
    bool configureSoftMute(uint8_t attenuation, uint8_t snr_threshold);

    /**
     * @brief Вмикає автоматичне регулювання підсилення або задає ручний індекс.
     *
     * @param enabled true для автоматичного регулювання.
     * @param gain_index Індекс підсилення при вимкненому автоматичному регулюванні.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setAgc(bool enabled, uint8_t gain_index);

    /**
     * @brief Читає поточний стан автоматичного регулювання підсилення.
     *
     * @param[out] status Стан регулювання та індекс підсилення.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool readAgcStatus(AgcStatus& status);

    /**
     * @brief Налаштовує декодер RDS для FM.
     *
     * @param enabled Дозволяє декодування RDS.
     * @param max_errors Максимальний рівень помилок кожного блоку від 0 до 3.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool configureRds(bool enabled, uint8_t max_errors);

    /**
     * @brief Задає окремий допустимий рівень помилок для кожного RDS-блоку.
     *
     * @param enabled Дозволяє декодування RDS.
     * @param error_a Максимальний рівень помилок блоку A від 0 до 3.
     * @param error_b Максимальний рівень помилок блоку B від 0 до 3.
     * @param error_c Максимальний рівень помилок блоку C від 0 до 3.
     * @param error_d Максимальний рівень помилок блоку D від 0 до 3.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool configureRdsBlocks(bool enabled, uint8_t error_a, uint8_t error_b, uint8_t error_c, uint8_t error_d);

    /**
     * @brief Задає джерела RDS-переривання й поріг FIFO.
     *
     * @param sources Маска подій RDS за описом у README.
     * @param fifo_count Поріг кількості груп від 0 до 25.
     * @return true Якщо обидві властивості записано. false - інакше.
     */
    bool configureRdsInterrupt(uint8_t sources, uint8_t fifo_count);

    /**
     * @brief Задає вимоги достовірності блоків B, C і D.
     *
     * @param block_b Поріг блоку B від 0 до 15.
     * @param block_c Поріг блоку C від 0 до 15.
     * @param block_d Поріг блоку D від 0 до 15.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool setRdsConfidence(uint8_t block_b, uint8_t block_c, uint8_t block_d);

    /**
     * @brief Читає стан RDS і за потреби вилучає групу з FIFO.
     *
     * @param[out] status Стан FIFO, блоки та рівні помилок.
     * @param acknowledge Скидає переривання RDS.
     * @param status_only Читає стан без вилучення групи.
     * @param clear_fifo Очищує FIFO; підтримка залежить від версії прошивки.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool readRds(RdsStatus& status, bool acknowledge = false, bool status_only = false, bool clear_fifo = false);

    /**
     * @brief Читає одну групу RDS і оновлює назву станції та радіотекст.
     *
     * @return true Якщо групу прочитано та оброблено. false - якщо групи немає або сталася помилка.
     */
    bool updateRds();

    /**
     * @brief Повертає останню повністю отриману назву станції.
     *
     * @return Рядок у кодуванні RDS або nullptr, якщо назва ще недоступна.
     */
    const char* getStationName() const;

    /**
     * @brief Повертає останній повністю отриманий радіотекст.
     *
     * @return Рядок у кодуванні RDS або nullptr, якщо текст ще недоступний.
     */
    const char* getRadioText() const;

    /**
     * @brief Налаштовує напрямок виходів GPO1–GPO3.
     *
     * @param outputs Маска виходів: біти 0–2 відповідають GPO1–GPO3.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool configureGpo(uint8_t outputs);

    /**
     * @brief Встановлює рівні GPO1–GPO3.
     *
     * @param levels Маска рівнів: біти 0–2 відповідають GPO1–GPO3.
     * @return true Якщо рівні записано. false - інакше.
     */
    bool setGpo(uint8_t levels);

    /**
     * @brief Встановлює параметри зовнішнього опорного сигналу.
     *
     * @param frequency_hz Частота після дільника 31130–34406 Гц або 0 для вимкнення AFC.
     * @param prescaler Дільник від 1 до 4095.
     * @param use_dclk true для тактування з DCLK, false для RCLK.
     * @return true Якщо обидві властивості записано. false - інакше.
     */
    bool configureReferenceClock(uint16_t frequency_hz, uint16_t prescaler, bool use_dclk = false);

    /**
     * @brief Налаштовує формат цифрового аудіовиходу.
     *
     * @param format Формат цифрового сигналу.
     * @param bits Розрядність семпла.
     * @param mono Примусове моно.
     * @param falling_edge Передавання за спадним фронтом DCLK.
     * @return true Якщо формат записано. false - інакше.
     */
    bool configureDigitalAudio(DigitalFormat format, DigitalBits bits, bool mono, bool falling_edge);

    /**
     * @brief Вмикає або вимикає цифровий аудіовихід.
     *
     * @param sample_rate Частота від 32000 до 48000 Гц або 0 для вимкнення.
     * @return true Якщо частоту записано. false - інакше.
     */
    bool setDigitalSampleRate(uint16_t sample_rate);

    /**
     * @brief Читає ідентифікатор бібліотеки мікросхеми для перевірки патча.
     *
     * @param crystal true для кварцового резонатора, false для зовнішнього RCLK.
     * @param[out] library_id Ідентифікатор бібліотеки прошивки.
     * @return true Якщо ідентифікатор прочитано. false - інакше.
     */
    bool readLibraryId(bool crystal, uint8_t& library_id);

    /**
     * @brief Завантажує сумісний SSB-патч і запускає AM-компонент.
     *
     * @param patch Масив 8-байтових команд патча.
     * @param size Розмір патча в байтах, кратний восьми.
     * @param library_id Ідентифікатор бібліотеки, для якої призначений патч.
     * @param crystal true для кварцового резонатора, false для зовнішнього RCLK.
     * @return true Якщо патч завантажено. false - при помилці або несумісності.
     */
    bool loadSsbPatch(const uint8_t* patch, uint32_t size, uint8_t library_id, bool crystal);

    /**
     * @brief Налаштовує частоту прийому SSB після завантаження патча.
     *
     * @param frequency Частота в кГц.
     * @param sideband Верхня або нижня бічна смуга.
     * @param antenna_capacitor Ємність антени; 0 для автоматичного вибору.
     * @return true Якщо команду виконано. false - інакше.
     */
    bool tuneSsb(uint16_t frequency, Sideband sideband, uint16_t antenna_capacitor = 0);

    /**
     * @brief Встановлює зміщення BFO для SSB.
     *
     * @param offset_hz Зміщення в герцах від -16383 до 16383.
     * @return true Якщо зміщення записано. false - інакше.
     */
    bool setSsbBfo(int16_t offset_hz);

    /**
     * @brief Налаштовує фільтр, AVC і синхронний AM у SSB-патчі.
     *
     * @param bandwidth Код смуги від 0 до 5 за документацією патча.
     * @param low_pass true для фільтра нижніх частот, false для смугового.
     * @param sync_am true для синхронного AM, false для SSB.
     * @param avc Дозволяє автоматичне регулювання гучності.
     * @param soft_mute_by_snr true для приглушення за SNR, false за RSSI.
     * @return true Якщо налаштування записано. false - інакше.
     */
    bool configureSsb(uint8_t bandwidth, bool low_pass, bool sync_am, bool avc, bool soft_mute_by_snr);

    /**
     * @brief Задає швидкість SSB soft mute.
     *
     * @param rate Код швидкості від 1 до 255.
     * @return true Якщо значення записано. false - інакше.
     */
    bool setSsbSoftMuteRate(uint8_t rate);

    /**
     * @brief Задає швидкості RF та IF AGC у режимі SSB.
     *
     * @param rf_attack Швидкість RF attack від 4 до 248 із кроком 4.
     * @param rf_release Швидкість RF release від 4 до 248 із кроком 4.
     * @param if_attack Швидкість IF attack від 4 до 248 із кроком 4.
     * @param if_release Швидкість IF release від 4 до 248 із кроком 4.
     * @return true Якщо всі значення записано. false - інакше.
     */
    bool configureSsbAgcRates(uint8_t rf_attack, uint8_t rf_release, uint8_t if_attack, uint8_t if_release);

    /**
     * @brief Записує властивість мікросхеми.
     *
     * @param property Номер властивості з AN332.
     * @param value Значення властивості.
     * @return true Якщо значення записано. false - інакше.
     */
    bool setProperty(uint16_t property, uint16_t value);

    /**
     * @brief Читає властивість мікросхеми.
     *
     * @param property Номер властивості з AN332.
     * @param[out] value Прочитане значення.
     * @return true Якщо значення прочитано. false - інакше.
     */
    bool getProperty(uint16_t property, uint16_t& value);

    /**
     * @brief Виконує команду SI4732 із аргументами й відповіддю за AN332.
     *
     * @param data Команда та аргументи, від 1 до 8 байтів.
     * @param size Кількість байтів команди.
     * @param[out] response Буфер відповіді або nullptr, якщо потрібен лише статус.
     * @param response_size Розмір відповіді разом із байтом статусу; 0 для статусу без буфера.
     * @param timeout_ms Максимальний час кожного очікування CTS.
     * @return true Якщо команду виконано без ERR. false - при помилці, тайм-ауті або неправильних аргументах.
     */
    bool command(const uint8_t* data, uint8_t size, uint8_t* response = nullptr,
                 uint8_t response_size = 0, uint32_t timeout_ms = 1000);

  private:
    /**
     * @brief Очищує накопичені дані RDS.
     */
    void clearRds();

    I2C_Bus* _i2c{nullptr};
    char _station_name[9]{};
    char _station_buffer[8]{};
    char _radio_text[65]{};
    char _text_buffer[64]{};
    uint16_t _program_id{0};
    uint16_t _text_segments{0};
    uint8_t _station_segments{0};
    uint8_t _address{0};
    Function _function{FUNCTION_FM};
    bool _powered{false};
    bool _ssb{false};
    bool _has_program_id{false};
    bool _has_station_name{false};
    bool _has_radio_text{false};
    bool _has_text_format{false};
    bool _text_ab{false};
    bool _text_version_b{false};
  };
}  // namespace pixeler
