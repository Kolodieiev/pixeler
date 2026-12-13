#pragma once

#include "lib/audio/mp3/AudioWorker.h"
#include "lib/audio/mp3/SpectrumVisualizer.h"
#include "context/IContext.h"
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
  virtual ~Mp3Context();

protected:
  virtual bool loop() override;
  virtual void update() override;

private:
  enum Mode : uint8_t
  {
    MODE_PLST_SEL = 0,
    MODE_TRACK_SEL,
    MODE_AUDIO_PLAY,
    MODE_PLST_MENU,
    MODE_SETTINGS,
    MODE_EQUALIZER,
    MODE_VISUALIZER,
    MODE_SD_UNCONN
  };

  enum SettingsItemID : uint16_t
  {
    ID_SETTINGS_ITEM = 65535,
    ID_SETTINGS_MONO = 1,
    ID_SETTINGS_AMP,
    ID_SETTINGS_EQ_ENABLED,
    ID_SETTINGS_EQ,
    ID_SETTINGS_VISUALIZER,
    ID_EQ_LOW,
    ID_EQ_MID,
    ID_EQ_HIGH,
    ID_VISUALIZER_SCREEN,
    ID_VISUALIZER_LED,
    ID_VISUALIZER_SENSITIVITY,
    ID_VISUALIZER_RELEASE,
    ID_VISUALIZER_SHARPNESS,
    ID_VISUALIZER_HIGH,
    ID_VISUALIZER_LOW,
    ID_VISUALIZER_MID,
    ID_VISUALIZER_LED_BRIGHTNESS,
    ID_VISUALIZER_LED_BAND
  };

  enum MenuItemID : uint8_t
  {
    ID_CONT_ITEM = 1,
    ID_ITEM_DEL,
  };

  enum Widget_ID : uint8_t
  {
    ID_F_MENU = 1,
    ID_PL_MENU,
    ID_D_MENU,
    ID_SCROLL,
    ID_TRACK_NAME,
    ID_STREAM_TITLE,
    ID_CUR_TRACK_TIME,
    ID_GEN_TRACK_TIME,
    ID_PLAY_BTN,
    ID_VOLUME_LBL,
    ID_VOLUME_IMG,
    ID_FORWARD_IMG,
    ID_REWIND_IMG,
    ID_PROGRESS,
    ID_MSG_LBL,
  };
  //
  void savePref();
  void loadPlayerSettings();
  void showSettingsTmpl();
  /**
   * @brief Додає скролбар меню налаштувань.
   *
   * @param layout Контейнер меню.
   */
  void addSettingsScrollbar(EmptyLayout* layout);
  void showEqualizerTmpl();
  void saveEqualizer();
  void applyEqualizerPreview();
  void showVisualizerSettings();
  void saveVisualizerSettings();

  /**
   * @brief Встановлює частоту процесора відповідно до аудіо та стану дисплея.
   *
   * @param radio_mode Чи працює онлайн-радіо.
   */
  void updateCpuFrequency(bool radio_mode);

  /**
   * @brief Вмикає або вимикає виведення спектра на вбудовані світлодіоди.
   *
     * @param enabled Чи потрібно увімкнути світлодіоди.
     * @param band Номер смуги спектра від 0 до 15.
     * @return true Якщо стан застосовано; false якщо світлодіоди не вдалося ініціалізувати.
     */
  bool setVisualizerLedEnabled(bool enabled, uint8_t band);
  //
  void showPlaylistsTmpl();
  void fillPlaylists();
  //
  void showTracksTmpl();
  void fillTracks(uint16_t track_pos);
  void makeMenuTracksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size);
  //
  void showPlaying(bool refresh = false);
  //
  bool playTrack(bool contn = false);
  bool playNext();
  bool playPrev();

  void volumeUp();
  void volumeDown();
  //
  void setStopState();

  bool updateTrackDuration();
  void updateTrackTime();

  void up();
  void down();

  void left();
  void leftPressed();

  void right();
  void rightPressed();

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

  void ok();
  void okPressed();
  void changeBackLight();

  void back();
  void backPressed();

  void showPlMenu();
  void hidePlMenu();
  //
  void showSDErrTmpl();
  //
  void updateTrackPos();
  //
  void indexPlaylists();
  void indexTracks();

  String getTrackPath(const char* dirname, const char* track_name) const;

  void handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);
  //
  void handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);

private:
  AudioWorker _audio;
  SpectrumVisualizer _visualizer{&_display, 10, UI_HEIGHT - 95, UI_WIDTH - 20, 55};
  uint32_t _spectrum_update_time{0};

  String _playlist_name;
  String _track_name;

  FileExplorer _explorer;
  const std::vector<FileInfo>& _playlists{_explorer.getEntries()};
  std::vector<FileInfo> _tracks;

  Label* _track_name_lbl;
  Label* _stream_title_lbl;
  Image* _play_btn;
  Label* _cur_track_time_lbl;
  Label* _gen_track_time_lbl;
  Label* _volume_lbl;
  ProgressBar* _progress;
  Label* _msg_lbl;
  ScrollBar* _scrollbar;
  FixedMenu* _context_menu;
  DynamicMenu* _tracks_list;
  FixedMenu* _playlists_list;
  FixedMenu* _settings_menu;
  SpinItem* _eq_items[3]{};
  SpinItem* _visualizer_items[8]{};
  ToggleItem* _visualizer_screen_toggle{nullptr};
  ToggleItem* _visualizer_led_toggle{nullptr};
  //
  unsigned long _upd_msg_time{0};
  unsigned long _seek_time{0};
  uint32_t _track_time{0};
  uint32_t _resume_time{0};
  uint16_t _track_pos{0};

  Mode _mode{MODE_PLST_SEL};

  uint8_t _try_next_counter{0};
  uint8_t _seek_count{0};
  int8_t _seek_direction{0};
  uint8_t _brightness;
  uint8_t _upd_counter{0};
  uint8_t _volume{5};

  int8_t _eq_gains[3]{};
  uint8_t _visualizer_sensitivity{3};
  uint8_t _visualizer_release{180};
  uint8_t _visualizer_sharpness{190};
  uint8_t _visualizer_high{3};
  uint8_t _visualizer_low{1};
  uint8_t _visualizer_mid{1};
  uint8_t _visualizer_led_brightness{255};
  uint8_t _visualizer_led_band{0};

  bool _visualizer_screen_enabled{true};
  bool _seek_long{false};
  bool _visualizer_led_enabled{false};
  bool _visualizer_led_active{false};
  bool _visualizer_editing{false};
  bool _is_new_track{true};
  bool _is_playing{false};
  bool _is_locked{false};
  bool _is_audio_amp_en{false};
  bool _is_radio_mode{false};
  bool _is_woken_up{false};
  bool _player_state_loaded{false};
  bool _settings_from_playing{false};
  bool _eq_editing{false};
};
