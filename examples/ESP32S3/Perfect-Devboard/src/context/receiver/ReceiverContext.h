#pragma once

#include <driver/i2s_std.h>
#include <vector>

#include "bus/I2C_Bus.h"
#include "context/IContext.h"
#include "i2s_config.h"
#include "lib/receiver/si4732/Si4732.h"
#include "widget/menu/FixedMenu.h"
#include "widget/progress/ProgressBar.h"
#include "widget/scrollbar/ScrollBar.h"
#include "widget/spinbox/SpinBox.h"
#include "widget/text/Label.h"

class ReceiverContext final : public pixeler::IContext
{
public:
  ReceiverContext();
  ~ReceiverContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  using StateHandler = void (ReceiverContext::*)();

  enum BandID : uint8_t
  {
    BAND_FM = 0,
    BAND_FM_WIDE,
    BAND_LW,
    BAND_MW,
    BAND_SW,
    BAND_COUNT
  };

  enum SettingsGroup : uint8_t
  {
    SETTINGS_AUDIO = 0,
    SETTINGS_FM,
    SETTINGS_AM,
    SETTINGS_I2S,
    SETTINGS_HW
  };

  enum WidgetID : uint8_t
  {
    ID_HEADER_LBL = 1,
    ID_BAND_LBL,
    ID_STATUS_LBL,
    ID_FREQ_CARD_LBL,
    ID_RDS_PS_LBL,
    ID_RDS_RT_LBL,
    ID_SIGNAL_LBL,
    ID_RSSI_BAR,
    ID_DETAILS_LBL,
    ID_VOLUME_LBL,
    ID_VOLUME_BAR,
    ID_HINT_LBL,
    ID_MENU,
    ID_SCROLLBAR,
    ID_CONTEXT_MENU,
    ID_SPINBOX
  };

  enum ItemID : uint8_t
  {
    // Контекстне меню
    ID_CTX_SEEK_UP = 1,
    ID_CTX_SEEK_DOWN,
    ID_CTX_SCAN_BAND,
    ID_CTX_DIRECT_FREQ,
    ID_CTX_BAND,
    ID_CTX_STEP,
    ID_CTX_MUTE,
    ID_CTX_BOOKMARKS,
    ID_CTX_SAVE_BOOKMARK,
    ID_CTX_AUDIO_SETTINGS,
    ID_CTX_MODE_SETTINGS,
    ID_CTX_I2S_SETTINGS,
    ID_CTX_HW_SETTINGS,
    ID_CTX_CHIP_INFO,

    // Звук та AGC
    ID_SET_VOLUME,
    ID_SET_MUTE_LEFT,
    ID_SET_MUTE_RIGHT,
    ID_SET_AGC_AUTO,
    ID_SET_AGC_GAIN,
    ID_SET_SOFT_MUTE_ATT,
    ID_SET_SOFT_MUTE_SNR,
    ID_SET_ANT_CAP,

    // Налаштування FM
    ID_SET_FM_DEEMPH,
    ID_SET_FM_FILTER,
    ID_SET_FM_RDS,
    ID_SET_FM_RDS_ERR,
    ID_SET_FM_FORCE_MONO,
    ID_SET_FM_HICUT,
    ID_SET_FM_MAX_ERR,
    ID_SET_FM_SEEK_SNR,
    ID_SET_FM_SEEK_RSSI,
    ID_SET_SEEK_WRAP,

    // Налаштування AM
    ID_SET_AM_FILTER,
    ID_SET_AM_PLN_REJECT,
    ID_SET_AM_DEEMPH,
    ID_SET_AM_AVC_GAIN,
    ID_SET_AM_SM_RATE,
    ID_SET_AM_SM_SLOPE,
    ID_SET_AM_SEEK_SNR,
    ID_SET_AM_SEEK_RSSI,

    // Налаштування I2S мосту
    ID_SET_I2S_BRIDGE,
    ID_SET_I2S_SCK,
    ID_SET_I2S_WS,
    ID_SET_I2S_SD,
    ID_SET_I2S_RATE,
    ID_SET_I2S_DCLK_REF,
    ID_SET_AUDIO_AMP,

    // Налаштування обладнання та I2C
    ID_SET_I2C_PORT,
    ID_SET_I2C_SDA,
    ID_SET_I2C_SCL,
    ID_SET_RST_PIN,
    ID_SET_I2C_ADDR,
    ID_SET_CRYSTAL,
    ID_SET_AUDIO_MODE,
    ID_SET_GPO_OUT,
    ID_SET_GPO_LVL,

    // Дії над закладками
    ID_BM_TUNE,
    ID_BM_DELETE
  };

  struct HwConfig
  {
    uint16_t digital_rate{48000};
    int8_t reset_pin{-1};
    uint8_t i2c_port{0};
    uint8_t i2c_sda{PIN_I2C_SDA};
    uint8_t i2c_scl{PIN_I2C_SCL};
    uint8_t i2c_addr{0x11};
    uint8_t i2s_sck{PIN_I2S_IN_SCK};
    uint8_t i2s_ws{PIN_I2S_IN_WS};
    uint8_t i2s_sd{PIN_I2S_IN_SD};
    pixeler::Si4732::Audio audio{pixeler::Si4732::AUDIO_ANALOG};
    uint8_t gpo_outputs{0};
    uint8_t gpo_levels{0};
    bool crystal{true};
    bool i2s_bridge{false};
    bool i2s_dclk_ref{true};
    bool audio_amp{false};
  };

  struct RadioConfig
  {
    uint16_t band_freq[BAND_COUNT]{10000, 8750, 198, 999, 7200};
    uint16_t fm_ant_cap{0};
    uint16_t am_ant_cap{0};
    uint16_t am_avc_gain{480};
    uint8_t band{BAND_FM};
    uint8_t fm_step{10};
    uint8_t am_step{9};
    uint8_t volume{35};
    uint8_t agc_gain{0};
    uint8_t fm_soft_mute_att{8};
    uint8_t fm_soft_mute_snr{4};
    uint8_t am_soft_mute_att{16};
    uint8_t am_soft_mute_snr{10};
    uint8_t am_soft_mute_rate{64};
    uint8_t am_soft_mute_slope{2};
    uint8_t fm_filter{pixeler::Si4732::FM_FILTER_AUTO};
    uint8_t am_filter{pixeler::Si4732::AM_FILTER_3_KHZ};
    uint8_t rds_max_err{1};
    uint8_t fm_hicut_level{0};
    uint8_t fm_max_tune_err{30};
    uint8_t fm_seek_snr{4};
    uint8_t fm_seek_rssi{20};
    uint8_t am_seek_snr{5};
    uint8_t am_seek_rssi{25};
    bool mute_left{false};
    bool mute_right{false};
    bool agc_enabled{true};
    bool fm_deemph_50us{true};
    bool fm_rds_enabled{true};
    bool fm_force_mono{false};
    bool am_deemph{false};
    bool am_pln_reject{true};
    bool seek_wrap{true};
  };

  struct StationEntry
  {
    uint16_t frequency{0};
    uint8_t band{BAND_FM};
    uint8_t rssi{0};
    uint8_t snr{0};
  };

  /**
   * @brief Завантажує налаштування апаратної частини та шини I2C.
   */
  void loadHwConfig();

  /**
   * @brief Зберігає налаштування апаратної частини та шини I2C.
   */
  void saveHwConfig();

  /**
   * @brief Завантажує збережені параметри приймача та перевіряє їх межі.
   */
  void loadRadioConfig();

  /**
   * @brief Зберігає поточні параметри приймача.
   */
  void saveRadioConfig();

  /**
   * @brief Завантажує список збережених закладок станцій.
   */
  void loadBookmarks();

  /**
   * @brief Зберігає список закладок станцій на носій.
   */
  void saveBookmarks();

  /**
   * @brief Коректно вимикає мікросхему та звільняє шину I2C.
   */
  void releaseHardware();

  /**
   * @brief Ініціалізує шину I2C, мікросхему SI4732 та застосовує поточні параметри.
   */
  void initHardware();

  /**
   * @brief Вмикає потрібний режим мікросхеми (FM або AM) та застосовує налаштування діапазону.
   *
   * @return true Якщо мікросхему запущено й налаштовано, інакше false.
   */
  bool startActiveBand();

  /**
   * @brief Застосовує всі активні налаштування аудіо, фільтрів, AGC, RDS і пошуку.
   */
  void applyAllSettings();

  /**
   * @brief Застосовує межі, крок і пороги апаратного пошуку для активного діапазону.
   */
  void applySeekSettings();

  /**
   * @brief Застосовує налаштування гучності, приглушення, AGC і Soft Mute.
   */
  void applyAudioSettings();

  /**
   * @brief Застосовує специфічні параметри FM-приймача.
   */
  void applyFmSettings();

  /**
   * @brief Застосовує специфічні параметри AM-приймача.
   */
  void applyAmSettings();

  /**
   * @brief Застосовує конфігурацію цифрового аудіо та виходів GPO.
   */
  void applyHwOptions();

  /**
   * @brief Вмикає живлення динаміка та, за потреби, підсилювача через співпроцесор.
   *
   * @return true Якщо живлення динаміка увімкнено, інакше false.
   */
  bool enableSpeakerOutput();

  /**
   * @brief Вимикає живлення динаміка та підсилювача через співпроцесор.
   */
  void disableSpeakerOutput();

  /**
   * @brief Ініціалізує та вмикає канал прийому I2S (I2S_NUM_1) із заданими пінами.
   *
   * @param sample_rate Частота дискретизації у Гц.
   * @return true Якщо канал успішно запущено, інакше false.
   */
  bool initI2sInput(uint32_t sample_rate);

  /**
   * @brief Вимикає та звільняє канал прийому I2S.
   */
  void deinitI2sInput();

  /**
   * @brief Ініціалізує та вмикає глобальний аудіовихід _i2s_out.
   *
   * @param sample_rate Частота дискретизації у Гц.
   * @return true Якщо вихід запущено, інакше false.
   */
  bool initI2sOutput(uint32_t sample_rate);

  /**
   * @brief Вимикає та звільняє глобальний аудіовихід _i2s_out.
   */
  void deinitI2sOutput();

  /**
   * @brief Запускає повний тракт мосту I2S (динамік, _i2s_out, I2S RX і задачу пересилання).
   *
   * @return true Якщо міст успішно запущено, інакше false.
   */
  bool startI2sBridge();

  /**
   * @brief Зупиняє задачу пересилання та вимикає I2S RX, _i2s_out і живлення динаміка.
   */
  void stopI2sBridge();

  /**
   * @brief Фонова задача FreeRTOS для пересилання PCM-потоку з I2S RX у _i2s_out.
   *
   * @param arg Вказівник на екземпляр ReceiverContext.
   */
  static void i2sBridgeTask(void* arg);

  /**
   * @brief Перемикає активний діапазон і налаштовує вказану частоту.
   *
   * @param new_band Новий діапазон.
   * @param freq Частота в одиницях нового діапазону.
   * @return true Якщо перемикання успішне, інакше false.
   */
  bool switchBand(uint8_t new_band, uint16_t freq);

  /**
   * @brief Повертає true, якщо активний діапазон працює в режимі FM.
   *
   * @return true Для FM-діапазонів, false для LW/MW/SW.
   */
  bool isFmBand() const;

  /**
   * @brief Повертає поточну частоту активного діапазону.
   *
   * @return Частота у 10 кГц (FM) або кГц (AM).
   */
  uint16_t getCurrentFreq() const;

  /**
   * @brief Встановлює частоту активного діапазону та налаштовує мікросхему.
   *
   * @param freq Нова частота в одиницях активного діапазону.
   * @return true Якщо команду налаштування виконано, інакше false.
   */
  bool tuneFrequency(uint16_t freq);

  /**
   * @brief Зміщує частоту на один крок угору або вниз.
   *
   * @param upwards true для збільшення частоти, false для зменшення.
   */
  void stepFrequency(bool upwards);

  /**
   * @brief Змінює гучність на вказаний приріст.
   *
   * @param delta Приріст гучності (додатний або від'ємний).
   */
  void changeVolume(int8_t delta);

  /**
   * @brief Перемикає повне приглушення обох аудіоканалів.
   */
  void toggleMute();

  /**
   * @brief Запускає апаратний пошук найближчої станції.
   *
   * @param upwards true для пошуку вгору, false для пошуку вниз.
   */
  void startSeek(bool upwards);

  /**
   * @brief Скасовує активний апаратний пошук або сканування.
   */
  void cancelSeek();

  /**
   * @brief Перевіряє стан поточного пошуку й оновлює інтерфейс.
   */
  void pollSeek();

  /**
   * @brief Запускає повне сканування поточного діапазону.
   */
  void startBandScan();

  /**
   * @brief Опитує якість сигналу та RDS на головному екрані.
   */
  void pollTelemetry();

  /**
   * @brief Оновлює віджети головного екрана актуальними даними.
   */
  void updateMainWidgets();

  /**
   * @brief Скидає вказівники на віджети перед зміною макета.
   */
  void clearWidgetPointers();

  /**
   * @brief Додає нижній рядок підказки керування до поточного макета.
   *
   * @param text Текст підказки.
   */
  void addFooterHint(const char* text);

  /**
   * @brief Створює стандартний екран із заголовком, меню, смугою прокрутки та підказкою.
   *
   * @param title Текст заголовка.
   * @param hint Текст нижньої підказки.
   * @param looped Чи зациклювати навігацію меню.
   */
  void createMenuScreen(const char* title, const char* hint, bool looped);

  /**
   * @brief Завершує налаштування смуги прокрутки після заповнення меню.
   */
  void finalizeMenuScrollbar();

  /**
   * @brief Обробляє навігацію вгору/вниз для активного меню зі смугою прокрутки.
   *
   * @return true Якщо було оброблено натискання UP або DOWN, інакше false.
   */
  bool handleMenuNav();

  /**
   * @brief Відображає екран помилки ініціалізації.
   *
   * @param msg Повідомлення про помилку.
   */
  void showErrorScreen(const char* msg);

  /**
   * @brief Обробляє введення на екрані помилки.
   */
  void handleErrorState();

  /**
   * @brief Відображає головний екран радіоприймача.
   */
  void showMainScreen();

  /**
   * @brief Обробляє введення та опитування телеметрії на головному екрані.
   */
  void handleMainState();

  /**
   * @brief Відкриває контекстне меню дій головного екрана.
   */
  void showContextMenu();

  /**
   * @brief Закриває контекстне меню та повертає керування головному екрану.
   */
  void hideContextMenu();

  /**
   * @brief Обробляє навігацію та вибір у контекстному меню.
   */
  void handleContextMenuState();

  /**
   * @brief Відображає екран вибору діапазону.
   */
  void showBandScreen();

  /**
   * @brief Обробляє вибір діапазону.
   */
  void handleBandState();

  /**
   * @brief Відображає екран вибору кроку налаштування.
   */
  void showStepScreen();

  /**
   * @brief Обробляє вибір кроку частоти.
   */
  void handleStepState();

  /**
   * @brief Відображає діалог прямого введення частоти.
   */
  void showDirectFreqScreen();

  /**
   * @brief Обробляє введення частоти в діалозі SpinBox.
   */
  void handleDirectFreqState();

  /**
   * @brief Відображає екран процесу сканування діапазону.
   */
  void showScanningScreen();

  /**
   * @brief Обробляє стан активного сканування діапазону.
   */
  void handleScanningState();

  /**
   * @brief Відображає список знайдених під час сканування станцій.
   */
  void showScanResultsScreen();

  /**
   * @brief Обробляє вибір станції зі списку результатів сканування.
   */
  void handleScanResultsState();

  /**
   * @brief Відображає список збережених закладок.
   */
  void showBookmarksScreen();

  /**
   * @brief Обробляє навігацію у списку закладок.
   */
  void handleBookmarksState();

  /**
   * @brief Відображає контекстне меню дій для обраної закладки.
   */
  void showBookmarkContextMenu();

  /**
   * @brief Обробляє дії контекстного меню закладки.
   */
  void handleBookmarkContextMenuState();

  /**
   * @brief Відображає екран налаштувань вказаної групи.
   *
   * @param group Група налаштувань.
   */
  void showSettingsScreen(SettingsGroup group);

  /**
   * @brief Обробляє навігацію та редагування на екрані налаштувань.
   */
  void handleSettingsState();

  /**
   * @brief Перемикає режим редагування для поточного елемента меню налаштувань.
   */
  void toggleSettingEdit();

  /**
   * @brief Змінює значення активного параметра налаштувань.
   *
   * @param forward true для збільшення / наступного значення, false для зменшення / попереднього.
   */
  void stepSettingValue(bool forward);

  /**
   * @brief Оновлює текстовий підпис поточного елемента вибору в меню налаштувань.
   *
   * @param item_id Ідентифікатор пункту меню.
   */
  void refreshOptionItemLabel(uint16_t item_id);

  /**
   * @brief Відображає інформацію про мікросхему та поточний стан сигналу.
   */
  void showChipInfoScreen();

  /**
   * @brief Обробляє вихід з екрана інформації про мікросхему.
   */
  void handleChipInfoState();

  /**
   * @brief Форматує частоту для відображення з одиницями вимірювання.
   *
   * @param band Діапазон.
   * @param freq Частота в одиницях діапазону.
   * @return Відформатований рядок частоти.
   */
  static String formatFrequency(uint8_t band, uint16_t freq);

private:
  pixeler::Si4732 _radio;
  std::vector<StationEntry> _scan_results;
  std::vector<StationEntry> _bookmarks;
  String _rds_station;
  String _rds_text;

  StateHandler _state_handler{nullptr};
  pixeler::I2C_Bus* _i2c_bus{nullptr};
  i2s_chan_handle_t _i2s_rx_handle{nullptr};
  TaskHandle_t _i2s_task_handle{nullptr};
  SemaphoreHandle_t _i2s_done_sem{nullptr};

  pixeler::Label* _band_lbl{nullptr};
  pixeler::Label* _status_lbl{nullptr};
  pixeler::Label* _freq_lbl{nullptr};
  pixeler::Label* _rds_ps_lbl{nullptr};
  pixeler::Label* _rds_rt_lbl{nullptr};
  pixeler::Label* _signal_lbl{nullptr};
  pixeler::Label* _details_lbl{nullptr};
  pixeler::Label* _volume_lbl{nullptr};
  pixeler::ProgressBar* _rssi_bar{nullptr};
  pixeler::ProgressBar* _volume_bar{nullptr};

  pixeler::FixedMenu* _menu{nullptr};
  pixeler::ScrollBar* _scrollbar{nullptr};
  pixeler::FixedMenu* _context_menu{nullptr};
  pixeler::SpinBox* _spinbox{nullptr};
  pixeler::Label* _scan_sub_lbl{nullptr};

  unsigned long _telemetry_ts{0};
  unsigned long _rds_ts{0};
  unsigned long _seek_poll_ts{0};
  unsigned long _seek_start_ts{0};

  RadioConfig _cfg;
  HwConfig _hw;
  pixeler::Si4732::SignalQuality _quality{};
  pixeler::Si4732::AgcStatus _agc_status{};

  uint16_t _last_scan_freq{0};
  uint16_t _scan_top_freq{0};
  uint8_t _library_id{0};
  SettingsGroup _settings_group{SETTINGS_AUDIO};

  bool _i2c_started{false};
  bool _hw_ready{false};
  bool _hw_changed{false};
  bool _cfg_dirty{false};
  bool _editing_item{false};
  bool _seeking{false};
  bool _scanning{false};
  bool _speaker_on{false};
  bool _amp_on{false};
  bool _i2s_out_started{false};
  volatile bool _i2s_stop_requested{false};
};
