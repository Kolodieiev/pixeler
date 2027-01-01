#pragma once

#include "context/IContext.h"
#include "lib/audio/AudioWorker.h"
#include "lib/visualizer/SpectrumVisualizer.h"
#include "manager/SettingsManager.h"
#include "manager/file/FileExplorer.h"
#include "widget/image/Image.h"
#include "widget/layout/EmptyLayout.h"
#include "widget/menu/DynamicMenu.h"
#include "widget/menu/FixedMenu.h"
#include "widget/menu/item/SpinItem.h"
#include "widget/menu/item/ToggleItem.h"
#include "widget/progress/ProgressBar.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class Mp3Context : public IContext
{
public:
  /**
   * @brief Створює плеєр та за потреби запускає трек або каталог.
   *
   * @param directory Абсолютний шлях до каталогу; порожній для звичайного запуску.
   * @param track Назва треку; порожня для запуску першого треку каталогу.
   */
  explicit Mp3Context(const String& directory = String(), const String& track = String());
  ~Mp3Context() override;

protected:
  bool loop() override;
  void update() override;

private:
  using StateHandler = void (Mp3Context::*)();
  enum class Action : uint8_t
  {
    NONE,
    UP,
    DOWN,
    SELECT,
    CONFIRM,
    OPEN_MENU,
    BACK,
    EXIT
  };

  /**
   * @brief Опитує кнопки в порядку пріоритету.
   *
   * @return Перша активна дія або Action::NONE.
   */
  Action readAction();

  /** @brief Обробляє список треків. */
  void handleTracks();

  /** @brief Обробляє кнопки плеєра. */
  void handlePlaying();

  /** @brief Обробляє контекстне меню треку. */
  void handleMenu();

  /** @brief Обробляє налаштування плеєра. */
  void handleSettings();

  /**
   * @brief Переміщує фокус і повзунок меню налаштувань.
   *
   * @param up true для руху вгору, false для руху вниз.
   */
  void moveSettingsFocus(bool up);

  /** @brief Обробляє еквалайзер. */
  void handleEqualizer();

  /** @brief Обробляє налаштування візуалізатора. */
  void handleVisualizer();

  /** @brief Обробляє налаштування часу таймера зупинки. */
  void handleStopTimer();

  /** @brief Переводить плату в Light Sleep до натискання кнопки. */
  void sleepAfterTimer();

  /** @brief Відновлює керування після відпускання кнопок пробудження. */
  void handleWakeRelease();

  /** @brief Обробляє вихід з екрана помилки. */
  void handleStorageError();

  enum SettingsItemID : uint16_t
  {
    ID_SETTINGS_ITEM = 65535,
    ID_SETTINGS_MONO = 1,
    ID_SETTINGS_EQ_ENABLED,
    ID_SETTINGS_COVER_ENABLED,
    ID_SETTINGS_TIMER_ENABLED,
    ID_SETTINGS_TIMER_TIME,
    ID_SETTINGS_EQ,
    ID_SETTINGS_VISUALIZER,
    ID_SETTINGS_NEOPIXEL,
    ID_EQ_LOW,
    ID_EQ_MID,
    ID_EQ_HIGH,
    ID_VISUALIZER_SCREEN,
    ID_VISUALIZER_SENSITIVITY,
    ID_VISUALIZER_RELEASE,
    ID_VISUALIZER_SHARPNESS,
    ID_VISUALIZER_HIGH,
    ID_VISUALIZER_LOW,
    ID_VISUALIZER_MID,
    ID_NEOPIXEL_ENABLED,
    ID_NEOPIXEL_LENGTH,
    ID_NEOPIXEL_BAND_FIRST,
    ID_NEOPIXEL_BAND_LAST = ID_NEOPIXEL_BAND_FIRST + 5,
    ID_NEOPIXEL_BRIGHTNESS
  };

  enum MenuItemID : uint8_t
  {
    ID_CONT_ITEM = 1,
    ID_ITEM_DEL,
  };

  enum WidgetId : uint8_t
  {
    ID_F_MENU = 1,
    ID_PL_MENU,
    ID_D_MENU,
    ID_SCROLL,
    ID_TRACK_NAME,
    ID_STREAM_TITLE,
    ID_CUR_TRACK_TIME,
    ID_GEN_TRACK_TIME,
    ID_STOP_TIMER,
    ID_STOP_TIMER_IMG,
    ID_TRACK_COVER,
    ID_PLAY_BTN,
    ID_VOLUME_LBL,
    ID_VOLUME_IMG,
    ID_PROGRESS,
    ID_MSG_LBL,
  };
  //

  /** @brief Відкриває каталог або запускає вибраний трек. */
  void selectTrack();

  /** @brief Перемикає відтворення або паузу. */
  void togglePlayback();

  /** @brief Виконує дію контекстного меню треку. */
  void selectMenuItem();

  /** @brief Відкриває або змінює вибране налаштування. */
  void selectSetting();

  /** @brief Перемикає вибраний параметр візуалізатора. */
  void editVisualizerItem();

  /** @brief Повертається до батьківського каталогу. */
  void openParent();

  /** @brief Відновлює екран, з якого відкрили налаштування. */
  void leaveSettings();

  /** @brief Зберігає позицію і повертає список треків. */
  void leavePlayback();

  /** @brief Зберігає стан відтворення та гучність. */
  void savePref();

  /** @brief Завантажує та застосовує налаштування плеєра. */
  void loadPlayerSettings();

  /** @brief Показує меню налаштувань звуку. */
  void showSettingsTmpl();

  /** @brief Показує налаштування часу таймера зупинки. */
  void showStopTimerTmpl();

  /** @brief Скидає таймер зупинки до встановленої тривалості. */
  void resetStopTimer();

  /**
   * @brief Додає скролбар меню налаштувань.
   *
   * @param layout Контейнер меню.
   */
  void addSettingsScrollbar(EmptyLayout* layout);

  /** @brief Показує налаштування еквалайзера. */
  void showEqualizerTmpl();

  /** @brief Зберігає налаштування еквалайзера. */
  void saveEqualizer();

  /** @brief Застосовує поточні значення еквалайзера для прослуховування. */
  void applyEqualizerPreview();

  /**
   * @brief Створює меню параметрів екранного візуалізатора або стрічок NeoPixel.
   *
   * @param id Ідентифікатор перемикача.
   * @param label Назва перемикача.
   * @param enabled Початковий стан перемикача.
   * @return Макет із меню для додавання параметрів.
   */
  EmptyLayout* createVisualizerLayout(uint16_t id, const char* label, bool enabled);

  /** @brief Показує налаштування візуалізатора. */
  void showVisualizerSettings();

  /** @brief Застосовує та зберігає налаштування візуалізатора. */
  void saveVisualizerSettings();

  /**
   * @brief Встановлює частоту процесора відповідно до аудіо та стану дисплея.
   *
   * @param radio_mode Чи працює онлайн-радіо.
   */
  void updateCpuFrequency(bool radio_mode);

  /** @brief Відновлює налаштування стрічок із карти пам'яті. */
  void loadNeoPixelSettings();

  /** @brief Показує налаштування виходів NeoPixel. */
  void showNeoPixelSettings();

  /** @brief Застосовує та зберігає налаштування стрічок. */
  void saveNeoPixelSettings();

  /**
   * @brief Застосовує прив'язки стрічок до смуг спектра.
   *
   * @param bands Шість номерів смуг від 0 до 15; -1 вимикає стрічку.
   * @param length Кількість світлодіодів у кожній стрічці.
   * @param enabled Чи потрібно увімкнути стрічки.
   * @return true Якщо конфігурацію застосовано; false якщо стрічку не вдалося створити.
   */
  bool applyNeoPixelSettings(const int8_t* bands, uint16_t length, bool enabled);

  /** @brief Показує початковий каталог аудіофайлів. */
  void showPlaylistsTmpl();

  /** @brief Показує повідомлення про помилку аудіопідсистеми. */
  void showAudioErrTmpl();

  /** @brief Показує екран очікування підключення USB-накопичувача. */
  void showUsbWaitTmpl();

  /** @brief Ініціалізує аудіопідсистему та файловий переглядач для активного сховища. */
  void initStorage(const String& directory = emptyString, const String& track = emptyString);

  /** @brief Обробляє помилку аудіопідсистеми (тільки вихід у меню). */
  void handleAudioError();

  /** @brief Очікує підключення USB-накопичувача або скасування. */
  void handleUsbWait();

  /** @brief Повертає кореневий шлях активного сховища (SD або USB). */
  const char* storageRoot() const;

  /** @brief Створює екран вибору треків. */
  void showTracksTmpl();

  /**
   * @brief Заповнює список файлів з вибраної позиції.
   *
   * @param track_pos Початкова позиція в каталозі.
   */
  void fillTracks(uint16_t track_pos);

  /**
   * @brief Створює сторінку пунктів списку треків.
   *
   * @param[out] items Створені пункти меню.
   * @param file_pos Початкова позиція в каталозі.
   * @param size Максимальна кількість пунктів.
   */
  void makeMenuTracksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size);

  /**
   * @brief Показує екран відтворення.
   *
   * @param refresh Чи відновлюється наявний екран відтворення.
   */
  void showPlaying(bool refresh = false);

  /**
   * @brief Приховує обкладинку на екрані відтворення та звільняє її пікселі.
   */
  void clearCover();

  /**
   * @brief Запускає вибраний трек.
   *
   * @param contn Чи відновлювати збережену позицію.
   * @return true Якщо трек запущено; false якщо його не вдалося відкрити.
   */
  bool playTrack(bool contn = false);

  /**
   * @brief Запускає наступний трек.
   *
   * @return true Якщо трек запущено; false якщо його немає або запуск не вдався.
   */
  bool playNext();

  /**
   * @brief Запускає попередній трек.
   *
   * @return true Якщо трек запущено; false якщо його немає або запуск не вдався.
   */
  bool playPrev();

  /** @brief Збільшує гучність. */
  void volumeUp();

  /** @brief Зменшує гучність. */
  void volumeDown();

  /** @brief Зупиняє відтворення та оновлює його екран. */
  void setStopState();

  /**
   * @brief Оновлює тривалість поточного треку.
   *
   * @return true Якщо тривалість доступна; false якщо вона ще невідома.
   */
  bool updateTrackDuration();

  /**
   * @brief Виводить час треку у форматі хвилини:секунди.
   *
   * @param[in,out] label Напис тривалості або поточної позиції.
   * @param seconds Час у секундах.
   */
  static void setTimeLabel(Label& label, uint32_t seconds);

  /** @brief Оновлює позицію поточного треку. */
  void updateTrackTime();

  /**
   * @brief Обробляє коротке натискання та утримання кнопок перемотування.
   *
   * @return true Якщо виконано дію плеєра; false якщо дії не було.
   */
  bool handleSeekInput();

  /**
   * @brief Перемотує трек зі збільшенням кроку під час утримання кнопки.
   *
   * @param direction Напрямок перемотування: -1 назад або 1 вперед.
   */
  void seek(int8_t direction);

  /** @brief Перемикає підсвітку дисплея та блокування кнопок. */
  void changeBackLight();

  /** @brief Показує контекстне меню каталогу. */
  void showPlMenu();

  /** @brief Закриває контекстне меню каталогу. */
  void hidePlMenu();

  /** @brief Показує екран помилки карти пам'яті або аудіо. */
  void showSDErrTmpl();

  /** @brief Індексує кореневий каталог аудіофайлів. */
  void indexPlaylists();

  /** @brief Індексує треки вибраного каталогу. */
  void indexTracks();

  /**
   * @brief Формує шлях до аудіофайла.
   *
   * @param dirname Каталог файлу.
   * @param track_name Назва файлу.
   * @return Шлях до треку.
   */
  String getTrackPath(const char* dirname, const char* track_name) const;

  /**
   * @brief Готує наступну сторінку треків.
   *
   * @param[out] items Створені пункти меню.
   * @param size Максимальна кількість пунктів.
   * @param cur_id Ідентифікатор поточного останнього пункту.
   */
  void handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);

  /**
   * @brief Передає запит наступної сторінки плеєру.
   *
   * @param[out] items Створені пункти меню.
   * @param size Максимальна кількість пунктів.
   * @param cur_id Ідентифікатор поточного останнього пункту.
   * @param arg Вказівник на контекст плеєра.
   */
  static void onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);

  /**
   * @brief Готує попередню сторінку треків.
   *
   * @param[out] items Створені пункти меню.
   * @param size Максимальна кількість пунктів.
   * @param cur_id Ідентифікатор поточного першого пункту.
   */
  void handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);

  /**
   * @brief Передає запит попередньої сторінки плеєру.
   *
   * @param[out] items Створені пункти меню.
   * @param size Максимальна кількість пунктів.
   * @param cur_id Ідентифікатор поточного першого пункту.
   * @param arg Вказівник на контекст плеєра.
   */
  static void onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);

private:
  AudioWorker _audio;
  SpectrumVisualizer _visualizer;
  uint32_t _spectrum_update_time{0};

  String _playlist_name;
  String _track_name;

  FileExplorer _explorer;
  std::vector<FileInfo> _tracks;

  Label* _track_name_lbl{nullptr};
  Label* _stream_title_lbl{nullptr};
  Image* _play_btn{nullptr};
  Image* _cover_img{nullptr};
  uint16_t* _cover_pixels{nullptr};
  Label* _cur_track_time_lbl{nullptr};
  Label* _gen_track_time_lbl{nullptr};
  Label* _volume_lbl{nullptr};
  Label* _stop_timer_lbl{nullptr};
  ProgressBar* _progress{nullptr};
  Label* _msg_lbl{nullptr};
  ScrollBar* _scrollbar{nullptr};
  FixedMenu* _context_menu{nullptr};
  DynamicMenu* _tracks_list{nullptr};
  FixedMenu* _settings_menu{nullptr};
  SpinItem* _eq_items[3]{};
  SpinItem* _visualizer_items[8]{};
  SpinItem* _stop_timer_item{nullptr};
  ToggleItem* _visualizer_toggle{nullptr};
  //
  unsigned long _upd_msg_time{0};
  unsigned long _seek_time{0};
  uint32_t _track_time{0};
  uint32_t _resume_time{0};
  uint32_t _stop_timer_remaining{0};
  uint32_t _stop_timer_tick{0};
  uint32_t _stop_timer_display_time{0};
  uint16_t _track_pos{0};
  uint16_t _stop_timer_minutes{10};

  StateHandler _state_handler{&Mp3Context::handleTracks};

  uint8_t _try_next_counter{0};
  uint8_t _seek_count{0};
  int8_t _seek_direction{0};
  uint8_t _upd_counter{0};
  uint8_t _volume{5};

  int8_t _eq_gains[3]{};
  uint8_t _visualizer_sensitivity{3};
  uint8_t _visualizer_release{180};
  uint8_t _visualizer_sharpness{190};
  uint8_t _visualizer_high{3};
  uint8_t _visualizer_low{1};
  uint8_t _visualizer_mid{1};

  bool _visualizer_screen_enabled{true};
  bool _seek_long{false};
  uint16_t _neo_length{16};
  int8_t _neo_bands[6]{-1, -1, -1, -1, -1, -1};
  uint8_t _neo_brightness{255};
  bool _neo_enabled{false};
  bool _neo_loaded{false};
  bool _neo_output_active{false};
  bool _visualizer_editing{false};
  bool _is_new_track{true};
  bool _is_playing{false};
  bool _is_locked{false};
  bool _is_radio_mode{false};
  bool _is_woken_up{false};
  bool _player_state_loaded{false};
  bool _settings_from_playing{false};
  bool _eq_editing{false};
  bool _stop_timer_enabled{false};
  bool _cover_enabled{false};
  bool _on_usb{false};
};
