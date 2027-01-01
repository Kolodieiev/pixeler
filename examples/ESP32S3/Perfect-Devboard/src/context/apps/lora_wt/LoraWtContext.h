/**
 * @file LoraWtContext.h
 * @brief GUI-застосунок цифрової рації LoRa для основної плати ESP32-S3 (Perfect-Devboard).
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <vector>

#include "WtAudioPlayer.h"
#include "WtModuleLink.h"
#include "WtProfile.h"
#include "WtProfileTransfer.h"
#include "context/IContext.h"
#include "context/KeyboardAdapter.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"
#include "widget/text/Label.h"
#include "widget/text/TextBox.h"

class LoraWtContext final : public pixeler::IContext
{
public:
  LoraWtContext();
  ~LoraWtContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  using StateHandler = void (LoraWtContext::*)();

  enum TextInputPurpose : uint8_t
  {
    INPUT_PROFILE_NAME = 0,
    INPUT_RECEIVED_NAME,
    INPUT_WIFI_PASSWORD
  };

  enum ProfileEditMode : uint8_t
  {
    EDIT_NEW = 0,
    EDIT_EXISTING,
    EDIT_DUPLICATE
  };

  enum WidgetID : uint16_t
  {
    ID_HEADER_LBL = 1,
    ID_CONN_DOT_LBL,
    ID_STATUS_LBL,
    ID_SIGNAL_LBL,
    ID_PROFILE_LBL,
    ID_FREQ_LBL,
    ID_PARAMS_LBL,
    ID_CRYPTO_LBL,
    ID_HINT_LBL,
    ID_MENU,
    ID_SCROLLBAR,
    ID_CTX_MENU,
    ID_TEXTBOX,
    ID_KEYBOARD
  };

  enum MainMenuItemID : uint16_t
  {
    ID_MAIN_PROFILES = 1,
    ID_MAIN_DECODER,
    ID_MAIN_I2C,
    ID_MAIN_HELP
  };

  enum ProfilesMenuItemID : uint16_t
  {
    ID_PROF_NEW = 1,
    ID_PROF_RECEIVE,
    ID_PROF_FIRST_ITEM = 10
  };

  enum ProfileCtxItemID : uint16_t
  {
    ID_CTX_APPLY = 1,
    ID_CTX_EDIT,
    ID_CTX_DUPLICATE,
    ID_CTX_SHARE,
    ID_CTX_DELETE
  };

  enum EditItemID : uint16_t
  {
    ID_EDIT_NAME = 1,
    ID_EDIT_CHANNEL,
    ID_EDIT_RATE,
    ID_EDIT_POWER,
    ID_EDIT_CODEC,
    ID_EDIT_ENCRYPT,
    ID_EDIT_REGEN_KEY,
    ID_EDIT_SAVE
  };

  enum DecoderItemID : uint16_t
  {
    ID_DEC_POST_FILTER = 1,
    ID_DEC_BASS_BOOST,
    ID_DEC_BETA,
    ID_DEC_GAMMA,
    ID_DEC_VOLUME,
    ID_DEC_OUT_LPF
  };

  enum I2cItemID : uint16_t
  {
    ID_I2C_PORT = 1,
    ID_I2C_SDA,
    ID_I2C_SCL,
    ID_I2C_INT
  };

  enum ProfileAction : uint8_t
  {
    PROF_ACT_NONE = 0,
    PROF_ACT_SET,
    PROF_ACT_CLEAR
  };

  void initHardware();
  void startWorker();
  void stopWorker();
  void attachIntIsr();
  void detachIntIsr();
  static void IRAM_ATTR onIntIsr(void* arg);
  static void workerTask(void* arg);
  void runWorker();
  WtModuleStatus getCachedStatus(bool* out_bus_ready = nullptr) const;
  void applyActiveProfile(const WtProfile& profile);
  void requestClearActiveProfile();
  void requestForceSync();
  void pushDecoderSettingsToWorker();

  void showMainScreen();
  void handleMainState();
  void updateMainStatusUI();

  void showMainMenu();
  void hideContextMenu();
  void handleMainMenuState();

  void showProfilesScreen();
  void handleProfilesState();
  void showProfileContextMenu();
  void handleProfileContextMenuState();

  void showProfileEditScreen(ProfileEditMode mode);
  void handleProfileEditState();
  void refreshProfileEditItems();
  void toggleEditSelection();
  void saveEditedProfile();

  void showShareScreen(const String& profile_name);
  void handleShareState();

  void showReceiveWaitScreen();
  void handleReceiveWaitState();

  void showTextInputScreen(TextInputPurpose purpose, const char* title, const String& initial_text);
  void handleTextInputState();

  void showDecoderSettingsScreen();
  void handleDecoderSettingsState();
  void refreshDecoderItems();

  void showI2cSettingsScreen();
  void handleI2cSettingsState();

  void showHelpScreen();
  void handleHelpState();
  void renderHelpPage();

  void addFooterHint(const char* text);
  void clearScreenPtrs();

  WtModuleLink _link;
  WtAudioPlayer _audio;
  WtProfileTransfer _transfer;
  KeyboardAdapter _input_keyboard;

  WtProfile _active_profile;
  WtProfile _edit_profile;
  WtProfile _pending_profile;
  WtDecoderSettings _decoder_settings;
  WtDecoderSettings _pending_decoder_settings;
  WtModuleStatus _cached_status;
  WtI2cConfig _i2c_cfg;
  WtI2cConfig _edit_i2c_cfg;

  std::vector<String> _profile_names;
  String _edit_original_name;
  String _selected_profile_name;

  StateHandler _state_handler{nullptr};
  SemaphoreHandle_t _worker_mutex{nullptr};
  std::atomic<TaskHandle_t> _worker_task{nullptr};

  pixeler::Label* _conn_dot_lbl{nullptr};
  pixeler::Label* _status_lbl{nullptr};
  pixeler::Label* _signal_lbl{nullptr};
  pixeler::Label* _profile_lbl{nullptr};
  pixeler::Label* _freq_lbl{nullptr};
  pixeler::Label* _params_lbl{nullptr};
  pixeler::Label* _crypto_lbl{nullptr};
  pixeler::Label* _card_status_lbl{nullptr};
  pixeler::Label* _card_sub_lbl{nullptr};

  pixeler::FixedMenu* _menu{nullptr};
  pixeler::FixedMenu* _ctx_menu{nullptr};
  pixeler::ScrollBar* _scrollbar{nullptr};
  pixeler::TextBox* _textbox{nullptr};
  pixeler::Keyboard* _keyboard{nullptr};

  TextInputPurpose _input_purpose{INPUT_PROFILE_NAME};
  ProfileEditMode _edit_mode{EDIT_NEW};
  WtProfileTransfer::ReceiveState _last_rx_ui_state{WtProfileTransfer::RX_IDLE};
  ProfileAction _pending_profile_action{PROF_ACT_NONE};
  uint8_t _help_page{0u};

  std::atomic<bool> _worker_running{false};
  std::atomic<bool> _worker_stop{false};
  std::atomic<bool> _status_dirty{false};
  std::atomic<bool> _force_sync_requested{false};
  int8_t _attached_int_pin{-1};
  bool _cached_bus_ready{false};
  bool _pending_decoder_dirty{false};
  bool _has_active_profile{false};
  bool _in_main_screen{false};
  bool _item_editing{false};
  bool _decoder_changed{false};
  bool _i2c_changed{false};
};
