#pragma once

#include "lib/audio/decoder/AudioWorker.h"
#include "lib/audio/decoder/SpectrumVisualizer.h"
#include "context/IContext.h"
#include "manager/SettingsManager.h"
#include "manager/file/FileExplorer.h"
#include "widget/image/Image.h"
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
   * @param directory Абсолютний шлях до каталогу або порожній рядок.
   * @param track Назва треку або порожній рядок для першого треку.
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
    ID_SETTINGS_MONO = 100,
    ID_SETTINGS_EQ_ENABLED,
    ID_SETTINGS_EQ,
    ID_SETTINGS_VISUALIZER,
    ID_EQ_LOW,
    ID_EQ_MID,
    ID_EQ_HIGH,
    ID_VISUALIZER_ENABLED,
    ID_VISUALIZER_SENSITIVITY,
    ID_VISUALIZER_RELEASE,
    ID_VISUALIZER_SHARPNESS,
    ID_VISUALIZER_HIGH,
    ID_VISUALIZER_LOW,
    ID_VISUALIZER_MID,
    ID_SETTINGS_SAVE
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
    ID_SETTINGS_BTN,
  };
  //
  void savePref();

  /**
   * @brief Завантажує налаштування звуку та візуалізатора.
   */
  void loadPlayerSettings();

  /**
   * @brief Відкриває головне меню налаштувань плеєра.
   */
  void showSettingsTmpl();

  /**
   * @brief Відкриває сенсорні налаштування еквалайзера.
   */
  void showEqualizerTmpl();

  /**
   * @brief Зберігає значення еквалайзера.
   */
  void saveEqualizer();

  /**
   * @brief Відкриває сенсорні налаштування візуалізатора.
   */
  void showVisualizerSettings();

  /**
   * @brief Зберігає та застосовує налаштування візуалізатора.
   */
  void saveVisualizerSettings();

  /**
   * @brief Встановлює частоту процесора відповідно до радіо та візуалізатора.
   *
   * @param radio_mode Чи працює онлайн-радіо.
   */
  void updateCpuFrequency(bool radio_mode);
  //
  void showPlaylistsTmpl();
  void fillPlaylists();
  void makeMenuPlaylistsItems(std::vector<MenuItem*>& items);
  //
  void showTracksTmpl();
  void fillTracks(uint16_t track_pos);
  void makeMenuTracksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size);
  //
  /**
   * @brief Відкриває або оновлює екран відтворення.
   *
   * @param refresh Чи відновлюється екран поточного треку.
   */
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
  void setTrackPosAt(uint16_t x, uint16_t y);

  void up();
  void down();

  void click();
  void okPressed();

  void back();

  void showPlMenu();
  void hidePlMenu();
  //
  void showSDErrTmpl();
  //
  void updateTrackPos();
  //
  void indexPlaylists();
  void indexTracks();

  IWidget* getSelectedItem(IMenu* menu);
  String getSelectedItemText(IMenu* menu);
  uint16_t getSelectedItemID(IMenu* menu);

  String getTrackPath(const char* dirname, const char* track_name) const;

  void handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);
  //
  void handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);

private:
  AudioWorker _audio;
  SpectrumVisualizer _visualizer{&_display, 10, UI_HEIGHT - 120, UI_WIDTH - 20, 55};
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
  FixedMenu* _context_menu;
  DynamicMenu* _tracks_list;
  FixedMenu* _playlist;
  FixedMenu* _settings_menu;
  SpinItem* _eq_items[3]{};
  SpinItem* _visualizer_items[6]{};
  ToggleItem* _visualizer_toggle{nullptr};
  //
  unsigned long _upd_msg_time{0};
  uint32_t _track_time{0};
  uint32_t _resume_time{0};
  uint16_t _track_pos{0};
  uint16_t _track_item_id{0};

  Mode _mode{MODE_PLST_SEL};

  uint8_t _attempt_to_play_next_counter{0};
  uint8_t _upd_counter{0};
  uint8_t _volume{5};
  int8_t _eq_gains[3]{};
  uint8_t _visualizer_sensitivity{3};
  uint8_t _visualizer_release{180};
  uint8_t _visualizer_sharpness{190};
  uint8_t _visualizer_high{3};
  uint8_t _visualizer_low{1};
  uint8_t _visualizer_mid{1};

  bool _is_new_track{true};
  bool _is_playing{false};
  bool _is_radio_mode{false};
  bool _settings_from_playing{false};
  bool _visualizer_enabled{true};
};
