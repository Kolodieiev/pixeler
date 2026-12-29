#pragma once
#include <Arduino.h>

namespace pixeler
{
  class I2C_Bus;

  class Rda5807m
  {
  public:
    enum Clock : uint8_t
    {
      CLOCK_32768_HZ = 0,
      CLOCK_12_MHZ = 1,
      CLOCK_13_MHZ = 2,
      CLOCK_19_2_MHZ = 3,
      CLOCK_24_MHZ = 5,
      CLOCK_26_MHZ = 6,
      CLOCK_38_4_MHZ = 7
    };

    enum Band : uint8_t
    {
      BAND_87_108 = 0,
      BAND_76_91 = 1,
      BAND_76_108 = 2,
      BAND_65_76 = 3
    };

    enum Spacing : uint8_t
    {
      SPACING_100_KHZ = 0,
      SPACING_200_KHZ = 1,
      SPACING_50_KHZ = 2,
      SPACING_25_KHZ = 3
    };

    struct Settings
    {
      Band band{BAND_87_108};
      Spacing spacing{SPACING_100_KHZ};
      uint8_t volume{8};
      uint8_t seek_threshold{8};
      bool mute{false};
      bool mono{false};
      bool bass{false};
      bool rds{false};
      bool soft_mute{true};
      bool de_emphasis_50us{true};
    };

    struct Status
    {
      uint32_t frequency_khz;
      uint8_t signal_level;
      bool ready;
      bool complete;
      bool seek_failed;
      bool stereo;
      bool station;
      bool rds_ready;
      bool rds_synchronized;
    };

    struct RdsGroup
    {
      uint16_t blocks[4];
      uint8_t error_a;
      uint8_t error_b;
      bool block_e;
    };

    /**
     * @brief Скидає та запускає приймач із заданими налаштуваннями.
     *
     * @param clock Частота опорного сигналу, що фактично подається на мікросхему.
     * @param settings Налаштування приймача.
     * @param frequency_khz Початкова частота в кГц.
     * @param bus Вказівник на шину I2C (nullptr — шина за замовчуванням, порт 0).
     * @return true Якщо приймач запущено і налаштування частоти розпочато. false - інакше.
     */
    bool begin(Clock clock, const Settings& settings, uint32_t frequency_khz, I2C_Bus* bus = nullptr);

    /**
     * @brief Запускає асинхронне налаштування на частоту.
     *
     * @param frequency_khz Частота в кГц, кратна кроку від нижньої межі діапазону.
     * @return true Якщо команду надіслано. false - якщо параметри некоректні, операція зайнята або сталася помилка.
     */
    bool tune(uint32_t frequency_khz);

    /**
     * @brief Запускає асинхронний пошук станції від поточної частоти.
     *
     * @param upwards Напрямок пошуку: true - вгору, false - вниз.
     * @param wrap true для переходу через межу діапазону, false для зупинки на межі.
     * @return true Якщо пошук запущено. false - якщо приймач зайнятий або сталася помилка.
     */
    bool search(bool upwards, bool wrap);

    /**
     * @brief Зупиняє активний пошук.
     *
     * @return true Якщо команду зупинки надіслано. false - якщо пошук не активний або сталася помилка.
     */
    bool stopSearch();

    /**
     * @brief Зчитує стан і звільняє завершену операцію налаштування або пошуку.
     *
     * @param[out] out_status Стан приймача.
     * @return true Якщо стан прочитано. false - інакше.
     */
    bool readStatus(Status& out_status);

    /**
     * @brief Зчитує доступну групу RDS без декодування її вмісту.
     *
     * @param[out] out_group Блоки групи та ознаки помилок.
     * @return true Якщо нову групу прочитано. false - якщо групи немає, RDS вимкнено або сталася помилка.
     */
    bool readRds(RdsGroup& out_group) const;

    /**
     * @brief Читає одну групу RDS і оновлює назву станції та радіотекст.
     *
     * @return true Якщо групу прочитано й оброблено. false - якщо приймач зайнятий, групи немає або сталася помилка.
     */
    bool updateRds();

    /**
     * @brief Повертає останню повністю отриману назву станції.
     *
     * @return Рядок PS або nullptr, якщо повної назви ще немає. Вказівник належить екземпляру.
     */
    const char* getStationName() const;

    /**
     * @brief Повертає останній повністю отриманий радіотекст.
     *
     * @return Рядок RT або nullptr, якщо повного радіотексту ще немає. Вказівник належить екземпляру.
     */
    const char* getRadioText() const;

    /**
     * @brief Повертає назву поточної композиції з тегу RT+ ITEM.TITLE.
     *
     * @return Назва або nullptr, якщо тег чи відповідний радіотекст недоступний. Вказівник належить екземпляру.
     */
    const char* getSongTitle() const;

    /**
     * @brief Повертає виконавця поточної композиції з тегу RT+ ITEM.ARTIST.
     *
     * @return Виконавець або nullptr, якщо тег чи відповідний радіотекст недоступний. Вказівник належить екземпляру.
     */
    const char* getSongArtist() const;

    /**
     * @brief Змінює гучність і стан приглушення.
     *
     * @param volume Гучність від 0 до 15.
     * @param mute true для приглушення.
     * @return true Якщо налаштування записано. false - якщо параметр некоректний, приймач зайнятий або сталася помилка.
     */
    bool setVolume(uint8_t volume, bool mute);

  private:
    /**
     * @brief Очищує накопичені дані RDS після зміни станції.
     *
     */
    void clearRds();

    /**
     * @brief Очищує теги та отримані з них дані композиції.
     *
     */
    void clearRtPlusTags();

    /**
     * @brief Оновлює назву та виконавця за збереженими тегами й радіотекстом.
     *
     */
    void updateRtPlusText();

    /**
     * @brief Послідовно записує регістри, починаючи з 02h.
     *
     * @param registers Значення регістрів.
     * @param count Кількість регістрів, не більше чотирьох.
     * @return true Якщо запис успішний. false - інакше.
     */
    bool writeRegisters(const uint16_t* registers, uint8_t count);

    /**
     * @brief Послідовно читає регістри, починаючи з 0Ah.
     *
     * @param[out] registers Прочитані значення.
     * @param count Кількість регістрів, не більше шести.
     * @return true Якщо читання успішне. false - інакше.
     */
    bool readRegisters(uint16_t* registers, uint8_t count) const;

    /**
     * @brief Повертає нижню межу вибраного діапазону.
     *
     * @param band Діапазон приймача.
     * @return Частота в кГц.
     */
    static uint32_t bandStart(Band band);

    /**
     * @brief Повертає верхню межу вибраного діапазону.
     *
     * @param band Діапазон приймача.
     * @return Частота в кГц.
     */
    static uint32_t bandEnd(Band band);

    /**
     * @brief Повертає вибраний крок каналів.
     *
     * @param spacing Крок каналів.
     * @return Крок у кГц.
     */
    static uint32_t channelSpacing(Spacing spacing);

    I2C_Bus* _i2c{nullptr};
    uint16_t _registers[4]{};
    char _station_name[9]{};
    char _station_buffer[8]{};
    char _radio_text[65]{};
    char _text_buffer[64]{};
    char _song_title[65]{};
    char _song_artist[65]{};
    uint16_t _program_id{0};
    uint16_t _text_segments{0};
    Band _band{BAND_87_108};
    Spacing _spacing{SPACING_100_KHZ};
    uint8_t _station_segments{0};
    uint8_t _rt_plus_group{0};
    uint8_t _title_start{0};
    uint8_t _title_length{0};
    uint8_t _artist_start{0};
    uint8_t _artist_length{0};
    bool _is_inited{false};
    bool _tuning{false};
    bool _seeking{false};
    bool _has_program_id{false};
    bool _has_station_name{false};
    bool _has_radio_text{false};
    bool _has_text_format{false};
    bool _text_ab{false};
    bool _text_version_b{false};
    bool _has_rt_plus_group{false};
    bool _has_rt_plus_item{false};
    bool _rt_plus_toggle{false};
    bool _rt_plus_running{false};
    bool _has_title{false};
    bool _has_artist{false};
  };
}  // namespace pixeler
