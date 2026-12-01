/**
 * @file SynthContext.h
 * @brief Повноекранний контекст поліфонічного синтезатора, драм-машини, крокових секвенсорів та varispeed-лупера
 * @details Підтримує гру з USB-клавіатури, керування потенціометрами (GPIO 12, 13, 14),
 * налаштування всіх модулів SynthGenerator, збереження/завантаження пресетів (.syn)
 * та імпорт/експорт аудіолупів (.wav) у каталозі /music/synth.
 */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "context/IContext.h"
#include "lib/synth/SynthGenerator.h"
#include "widget/menu/FixedMenu.h"
#include "widget/progress/ProgressBar.h"
#include "widget/text/Label.h"
#include "widget/text/TextBox.h"

#if defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)

namespace pixeler
{
  class SynthContext final : public IContext
  {
  public:
    SynthContext();
    virtual ~SynthContext() override;

  protected:
    virtual bool loop() override;
    virtual void update() override;

  private:
    enum : uint8_t
    {
      POT_COUNT = 3u,
      PIANO_KEY_COUNT = 29u,
      SEQ_MAX_STEPS = 32u,
      SEQ_MAX_POLY = 4u,
      SEQ_PAGE_STEPS = 16u,
      DRUM_TRACK_COUNT = 8u,
    };

    enum ViewMode : uint8_t
    {
      VIEW_ERR = 0u,
      VIEW_MAIN,
      VIEW_CONTEXT_MENU,
      VIEW_SETTINGS_MENU,
      VIEW_SEQUENCER,
      VIEW_DRUM_SEQ,
      VIEW_FILE_LIST,
      VIEW_TEXT_INPUT,
    };

    enum SettingsCategory : uint8_t
    {
      CAT_OSC = 0u,
      CAT_ADSR,
      CAT_FILTER_LFO,
      CAT_FX,
      CAT_RHYTHM_ARP,
      CAT_DRUMS,
      CAT_LOOPER_MIX,
    };

    enum PotBank : uint8_t
    {
      BANK_FILTER = 0u,
      BANK_ADSR,
      BANK_LFO_OSC,
      BANK_FX,
      BANK_MIX,
      BANK_SPEED_DRUM,
      BANK_COUNT,
    };

    enum FileListMode : uint8_t
    {
      FILES_LOAD_PRESET = 0u,
      FILES_IMPORT_WAV_REPLACE,
      FILES_IMPORT_WAV_OVERLAY,
    };

    enum TextInputMode : uint8_t
    {
      INPUT_SAVE_PRESET = 0u,
      INPUT_EXPORT_WAV,
    };

    enum WidgetID : uint8_t
    {
      ID_ERR_LBL = 1u,
      ID_HEADER_LBL,
      ID_OSC_INFO_LBL,
      ID_MOD_INFO_LBL,
      ID_CLOCK_INFO_LBL,
      ID_LOOP_INFO_LBL,
      ID_LOOP_PROG_BAR,
      ID_SEQ_BAR_LBL,
      ID_POTS_INFO_LBL,
      ID_HINT_LBL,
      ID_C_MENU,
      ID_SETTINGS_MENU,
      ID_FILE_MENU,
      ID_NAME_TB,
      ID_SEQ_STEP_INFO_LBL,
      ID_SEQ_GRID_LBL,
      ID_SEQ_NOTES_LBL,
      ID_DRUM_INFO_LBL,
      ID_DRUM_GRID_LBL,
      ID_DRUM_TRACKS_LBL,
    };

    enum ContextItemID : uint8_t
    {
      CID_OSC = 1u,
      CID_ADSR,
      CID_FILTER_LFO,
      CID_FX,
      CID_RHYTHM_ARP,
      CID_DRUMS,
      CID_LOOPER_MIX,
      CID_SEQUENCER,
      CID_DRUM_SEQ,
      CID_LOAD_PRESET,
      CID_SAVE_PRESET,
      CID_IMPORT_WAV_REPLACE,
      CID_IMPORT_WAV_OVERLAY,
      CID_EXPORT_WAV,
      CID_RESET_PATCH,
      CID_EXIT,
    };

#pragma pack(push, 1)
    struct SynthPreset
    {
      uint32_t magic;
      uint16_t version;

      float detune;
      float pulse_width;
      float sub_osc_level;
      float noise_level;
      float stereo_spread;
      float glide;

      float attack;
      float decay;
      float sustain;
      float release;

      float filter_cutoff;
      float filter_resonance;
      float filter_env_amount;

      float lfo_rate;
      float lfo_depth;

      float drive;
      float bitcrush;
      float chorus_mix;
      float delay_time;
      float delay_feedback;
      float delay_mix;
      float reverb_room;
      float reverb_damp;
      float reverb_mix;

      float master_volume;
      float loop_volume;
      float overdub_feedback;
      float loop_speed;

      float bpm;
      float swing;
      float metronome_volume;
      float seq_gate;

      float drum_volume;
      float drum_track_vol[DRUM_TRACK_COUNT];
      float drum_track_tune[DRUM_TRACK_COUNT];
      float drum_track_decay[DRUM_TRACK_COUNT];

      uint8_t wave_type;
      int8_t octave_shift;
      uint8_t mono_mode;
      uint8_t scale_type;
      uint8_t scale_root;

      uint8_t filter_type;
      uint8_t lfo_target;
      uint8_t lfo_wave;

      uint8_t delay_sync;
      uint8_t delay_ping_pong;

      uint8_t metronome_enabled;
      uint8_t note_quantize;
      uint8_t loop_quantize;

      uint8_t arp_mode;
      uint8_t arp_rate;
      uint8_t arp_octaves;
      uint8_t arp_latch;

      uint8_t seq_length;
      int8_t seq_transpose;

      uint8_t drum_length;
      uint8_t drum_send_to_fx;
      uint8_t drum_mute_mask;

      uint8_t loop_reverse;
      uint8_t loop_sync_bpm;

      uint8_t pots_enabled;
      uint8_t pot_bank;

      uint8_t seq_notes[SEQ_MAX_STEPS][SEQ_MAX_POLY];
      uint8_t seq_counts[SEQ_MAX_STEPS];
      uint8_t seq_accents[SEQ_MAX_STEPS];
      uint8_t seq_slides[SEQ_MAX_STEPS];

      uint8_t drum_masks[SEQ_MAX_STEPS];
      uint8_t drum_accents[SEQ_MAX_STEPS];
    };
#pragma pack(pop)

    /**
     * @brief Ініціалізує структуру пресету музичними налаштуваннями за замовчуванням.
     */
    void initDefaultPreset();

    /**
     * @brief Завантажує один із вбудованих тембрів синтезатора (0..7) із синхронізацією _preset.
     *
     * @param preset_idx Індекс тембру (0..7).
     */
    void applyBuiltInSynthPreset(uint8_t preset_idx);

    /**
     * @brief Завантажує один із вбудованих драм-патернів (0..5) із синхронізацією _preset.
     *
     * @param preset_idx Індекс патерну (0..5).
     */
    void applyBuiltInDrumPreset(uint8_t preset_idx);

    /**
     * @brief Застосовує всі параметри з _preset до екземпляра SynthGenerator.
     */
    void applyPresetToSynth();

    /**
     * @brief Повністю синхронізує патерн мелодичного секвенсора з _preset у SynthGenerator.
     */
    void syncSequencerToSynth();

    /**
     * @brief Повністю синхронізує патерн драм-машини з _preset у SynthGenerator.
     */
    void syncDrumsToSynth();

    /**
     * @brief Зчитує актуальний патерн драм-машини з SynthGenerator у _preset (після живого запису).
     */
    void syncDrumsFromSynth();

    /**
     * @brief Перевіряє та за потреби створює каталог /music/synth на SD-карті.
     *
     * @return true - Якщо каталог готовий до роботи.
     * @return false - Якщо SD не примонтована або створення не вдалося.
     */
    bool ensureSynthDir();

    /**
     * @brief Зберігає поточний пресет у бінарний файл .syn.
     *
     * @param name Ім'я файлу без шляху та розширення.
     * @return true - У разі успіху.
     * @return false - У разі помилки запису.
     */
    bool savePreset(const String& name);

    /**
     * @brief Завантажує пресет із файлу .syn, валідує поля та застосовує до синтезатора.
     *
     * @param filename Ім'я файлу з розширенням у каталозі /music/synth.
     * @return true - У разі успішного завантаження.
     * @return false - Якщо файл пошкоджено або не знайдено.
     */
    bool loadPreset(const String& filename);

    /**
     * @brief Запускає фонову задачу FreeRTOS для імпорту або експорту WAV-файлу лупера.
     *
     * @param full_path Шлях до файлу без точки монтування.
     * @param is_export true - експорт лупера у WAV; false - імпорт WAV у лупер.
     * @param overlay Якщо true під час імпорту - накладає WAV поверх поточної доріжки.
     */
    void startWavIoTask(const String& full_path, bool is_export, bool overlay);

    /**
     * @brief Робоча функція задачі FreeRTOS для виконання WAV I/O без блокування UI.
     *
     * @param arg Вказівник на екземпляр SynthContext.
     */
    static void __wavIoTask(void* arg);

    /**
     * @brief Зчитує та згладжує значення потенціометрів на GPIO 12, 13, 14.
     */
    void pollPotentiometers();

    /**
     * @brief Застосовує нормалізоване значення конкретного потенціометра згідно з активним банком.
     *
     * @param pot_idx Індекс потенціометра (0..2).
     * @param norm Нормалізоване значення [0.0f, 1.0f].
     */
    void applyPotValue(uint8_t pot_idx, float norm);

    /**
     * @brief Перемикає активний банк потенціометрів і скидає захват (soft takeover).
     */
    void cyclePotBank();

    /**
     * @brief Перемикає стан лупера однією кнопкою: EMPTY->REC, REC->PLAY, PLAY->OVERDUB, OVERDUB->PLAY.
     */
    void triggerSmartLooper();

    /**
     * @brief Змінює швидкість відтворення лупера з фіксацією точно на 1.00x.
     *
     * @param dir Напрямок зміни (-1 або +1).
     * @param fine Якщо true - малий крок (0.01x), інакше 0.05x.
     */
    void adjustLoopSpeed(int8_t dir, bool fine);

    /**
     * @brief Оновлює таймери утримання Enter та Backspace.
     */
    void pollKeyHolds();

    /**
     * @brief Скидає вказівники на віджети перед зміною макета екрана.
     */
    void clearWidgetPtrs();

    /**
     * @brief Відображає екран помилки ініціалізації.
     *
     * @param msg Текст помилки.
     */
    void showErrTmpl(const String& msg);

    /**
     * @brief Відображає головний екран гри та моніторингу синтезатора.
     */
    void showMainTmpl();

    /**
     * @brief Оновлює динамічні показники на головному екрані.
     */
    void refreshMainUi();

    /**
     * @brief Відображає повноекранне меню налаштувань як окремий макет.
     *
     * @param restore_focus Якщо true - відновлює останній обраний пункт меню.
     */
    void showContextMenu(bool restore_focus = true);

    /**
     * @brief Відображає меню налаштувань обраної категорії.
     *
     * @param cat Категорія параметрів.
     */
    void showSettingsTmpl(SettingsCategory cat);

    /**
     * @brief Заповнює пункти меню параметрів поточної категорії.
     */
    void populateSettingsMenu();

    /**
     * @brief Оновлює текст поточного активного пункту в меню налаштувань.
     */
    void updateCurrentSettingLabel();

    /**
     * @brief Оновлює текст усіх пунктів у поточному меню налаштувань.
     */
    void refreshAllSettingLabels();

    /**
     * @brief Змінює значення активного параметра в меню налаштувань.
     *
     * @param dir Напрямок зміни (-1 або +1).
     * @param fine Якщо true - малий крок зміни.
     */
    void adjustSetting(int8_t dir, bool fine);

    /**
     * @brief Формує текстовий рядок "Назва: значення" для пункту меню налаштувань.
     *
     * @param item_id Ідентифікатор параметра в поточній категорії.
     * @return String
     */
    String formatSettingItem(uint16_t item_id) const;

    /**
     * @brief Відображає екран редактора мелодичного крокового секвенсора.
     *
     * @param from_menu true - якщо відкрито з меню (для повернення назад у меню).
     */
    void showSequencerTmpl(bool from_menu);

    /**
     * @brief Оновлює сітку кроків та список нот у редакторі мелодичного секвенсора.
     */
    void refreshSequencerUi();

    /**
     * @brief Додає або видаляє ноту на вибраному кроці секвенсора.
     *
     * @param midi_note Номер MIDI-ноти.
     */
    void toggleSequencerNote(uint8_t midi_note);

    /**
     * @brief Відображає екран редактора драм-секвенсора.
     *
     * @param from_menu true - якщо відкрито з меню (для повернення назад у меню).
     */
    void showDrumSeqTmpl(bool from_menu);

    /**
     * @brief Оновлює сітку ударних та індикацію обраного каналу в редакторі драм-машини.
     */
    void refreshDrumSeqUi();

    /**
     * @brief Відображає список файлів (.syn або .wav) у каталозі /music/synth.
     *
     * @param mode Призначення списку файлів.
     */
    void showFileListTmpl(FileListMode mode);

    /**
     * @brief Відображає вікно вводу імені файлу для збереження пресету або експорту WAV.
     *
     * @param mode Режим збереження.
     */
    void showTextInputTmpl(TextInputMode mode);

    /**
     * @brief Додає рядок підказок керування в нижній частині екрана.
     *
     * @param text Текст підказки.
     * @param lines Кількість рядків.
     */
    void addHintLabel(const String& text, uint8_t lines);

    /**
     * @brief Обробляє коротке натискання Enter залежно від активного вікна.
     */
    void handleEnterClick();

    /**
     * @brief Обробляє утримання Enter (відкриття меню, збереження або очищення).
     */
    void handleEnterHold();

    /**
     * @brief Обробляє коротке натискання Backspace (стирання / повернення на рівень вище).
     */
    void handleBackspaceClick();

    /**
     * @brief Обробляє утримання Backspace (швидке повернення на головний екран або вихід).
     */
    void handleBackspaceHold();

    /**
     * @brief Обробляє натискання клавіші USB-клавіатури в потоці UI.
     *
     * @param keycode HID-код клавіші.
     * @param modifiers Бітова маска модифікаторів.
     * @param ascii ASCII-символ (якщо є).
     */
    void handleKeyDownUi(uint8_t keycode, uint8_t modifiers, uint8_t ascii);

    /**
     * @brief Обробляє відпускання клавіші USB-клавіатури в потоці UI.
     *
     * @param keycode HID-код клавіші.
     */
    void handleKeyUpUi(uint8_t keycode);

    /**
     * @brief Перетворює HID-код клавіші на індекс віртуальної клавіатури фортепіано.
     *
     * @param keycode HID-код клавіші.
     * @return int8_t Індекс (0..PIANO_KEY_COUNT-1) або -1, якщо клавіша не музична.
     */
    int8_t keycodeToPianoIndex(uint8_t keycode) const;

    /**
     * @brief Форматує номер MIDI-ноти у вигляд "C4", "F#5" тощо.
     *
     * @param midi_note Номер MIDI-ноти (0..127).
     * @return String
     */
    String midiToNoteName(uint8_t midi_note) const;

    /**
     * @brief Коректно відключає обробники клавіатури, зупиняє синтезатор і виходить у меню.
     */
    void exitToMenu();

    /**
     * @brief Обробник події натискання клавіші USB-клавіатури (викликається з потоку USB Host).
     *
     * @param event Структура події клавіатури.
     * @param arg Вказівник на SynthContext.
     */
    static void __keyPressedHandler(const EspUsbHostKeyboardEvent& event, void* arg);

    /**
     * @brief Обробник події відпускання клавіші USB-клавіатури (викликається з потоку USB Host).
     *
     * @param event Структура події клавіатури.
     * @param arg Вказівник на SynthContext.
     */
    static void __keyReleasedHandler(const EspUsbHostKeyboardEvent& event, void* arg);

  private:
    SynthGenerator _synth;
    SynthPreset _preset{};

    String _io_path;

    TaskHandle_t _io_task_handle{nullptr};
    SemaphoreHandle_t _io_done_sem{nullptr};

    Label* _osc_info_lbl{nullptr};
    Label* _mod_info_lbl{nullptr};
    Label* _clock_info_lbl{nullptr};
    Label* _loop_info_lbl{nullptr};
    ProgressBar* _loop_prog_bar{nullptr};
    Label* _seq_bar_lbl{nullptr};
    Label* _pots_info_lbl{nullptr};

    Label* _seq_step_info_lbl{nullptr};
    Label* _seq_grid_lbl{nullptr};
    Label* _seq_notes_lbl{nullptr};

    Label* _drum_info_lbl{nullptr};
    Label* _drum_grid_lbl{nullptr};
    Label* _drum_tracks_lbl{nullptr};

    FixedMenu* _context_menu{nullptr};
    FixedMenu* _settings_menu{nullptr};
    FixedMenu* _file_menu{nullptr};
    TextBox* _name_tb{nullptr};

    unsigned long _ui_upd_ts{0u};
    unsigned long _pot_poll_ts{0u};
    unsigned long _enter_down_ts{0u};
    unsigned long _bs_down_ts{0u};

    float _pot_filtered[POT_COUNT]{0.0f, 0.0f, 0.0f};
    float _pot_applied[POT_COUNT]{-1.0f, -1.0f, -1.0f};
    float _pot_anchor[POT_COUNT]{0.0f, 0.0f, 0.0f};

    uint16_t _last_cmenu_focus{0u};

    int8_t _held_piano_midi[PIANO_KEY_COUNT]{};

    ViewMode _view_mode{VIEW_MAIN};
    SettingsCategory _settings_cat{CAT_OSC};
    FileListMode _file_list_mode{FILES_LOAD_PRESET};
    TextInputMode _text_input_mode{INPUT_SAVE_PRESET};

    uint8_t _seq_cursor_step{0u};
    uint8_t _seq_edit_note{60u};
    uint8_t _drum_cursor_step{0u};
    uint8_t _drum_edit_track{0u};
    uint8_t _synth_preset_idx{0u};
    uint8_t _drum_preset_idx{0u};
    uint8_t _last_looper_state{0xFFu};

    bool _pot_latched[POT_COUNT]{false, false, false};
    bool _pots_inited{false};
    bool _seq_playing{false};
    bool _seq_recording{false};
    bool _drum_playing{false};
    bool _drum_recording{false};
    bool _return_to_menu{false};
    bool _enter_down{false};
    bool _enter_hold_handled{false};
    bool _bs_down{false};
    bool _bs_hold_handled{false};
    bool _io_export{false};
    bool _io_overlay{false};
    volatile bool _io_busy{false};
    volatile bool _is_exiting{false};
  };
}  // namespace pixeler

#endif  // defined(KEYBOARD_SUPPORT) && !defined(CONFIG_IDF_TARGET_ESP32)
