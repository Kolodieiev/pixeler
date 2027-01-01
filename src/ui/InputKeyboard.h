#pragma once

#include "driver/graphics/DisplayWrapper.h"
#include "widget/keyboard/Keyboard.h"

namespace pixeler
{
  class TextBox;

  class InputKeyboard
  {
  public:
    using Filter = bool (*)(const String& text, const String& key);

    enum KeyMask : uint8_t
    {
      KEY_NONE = 0,
      KEY_UP = 1u << 0,
      KEY_DOWN = 1u << 1,
      KEY_LEFT = 1u << 2,
      KEY_RIGHT = 1u << 3,
      KEY_OK = 1u << 4,
      KEY_BACK = 1u << 5,
      KEY_R_UP = 1u << 6,
      KEY_R_DOWN = 1u << 7
    };

    struct Style
    {
      const uint8_t* font{font_6x12};
      uint16_t width{UI_WIDTH};
      uint16_t height{100};
      uint16_t dialog_y{50};
      uint16_t back_color{0x0000};
      uint16_t key_back_color{0x2104};
      uint16_t key_text_color{0xFFFF};
      uint16_t focus_back_color{0x39E7};
      uint16_t focus_border_color{0x05FF};
      uint16_t hold_repeat_ms{120};
      uint16_t long_press_ms{1000};
      uint8_t row_height{19};
      uint8_t key_height{17};
    };

    enum class Action : uint8_t
    {
      NONE,
      CONFIRM,
      BACK,
      UP,
      DOWN,
      LEFT,
      RIGHT,
      UNDO,
      ERASE,
      DEL,
      SPACE,
      ENTER,
      TAB,
      HOME,
      END,
      DUPLICATE,
      SELECT_MODE,
      COPY,
      CUT,
      PASTE,
      MENU,
      SUBMIT,
      CANCEL
    };

    InputKeyboard() = default;

    /**
     * @brief Створює контролер клавіатури із заданим оформленням і таймінгами.
     *
     * @param style Параметри оформлення, розмірів і таймінгів.
     */
    explicit InputKeyboard(const Style& style);

    /**
     * @brief Оновлює параметри оформлення та таймінги клавіатури.
     *
     * @param style Нові параметри оформлення.
     */
    void setStyle(const Style& style);

    /**
     * @brief Створює клавіатуру однорядкового поля з початковою англійською розкладкою.
     *
     * @param id Ідентифікатор віджета.
     * @param uppercase Чи починати з великих літер.
     * @return Віджет, який потрібно передати у власність контейнера.
     */
    Keyboard* createDialog(uint16_t id, bool uppercase = false);

    /**
     * @brief Створює клавіатуру редактора з клавішами переносу рядка і табуляції.
     *
     * @param id Ідентифікатор віджета.
     * @param ukrainian Чи ввімкнути українську розкладку.
     * @param uppercase Чи ввімкнути верхній регістр.
     * @param symbols Чи показати символи.
     * @return Віджет, який потрібно передати у власність контейнера.
     */
    Keyboard* createEditor(uint16_t id, bool ukrainian, bool uppercase, bool symbols);

    /**
     * @brief Відновлює клавіатуру редактора з останньою розкладкою.
     *
     * @param id Ідентифікатор віджета.
     * @return Віджет, який потрібно передати у власність контейнера.
     */
    Keyboard* createEditor(uint16_t id);

    /**
     * @brief Обробляє навігацію, перемикання розкладки та комбінації за бітовою маскою утримуваних кнопок.
     *
     * @param[in,out] keyboard Клавіатура або nullptr для керування курсором редактора.
     * @param held_mask Бітова маска KeyMask поточно утримуваних кнопок.
     * @return Дія для поля або NONE, якщо ввід уже оброблено.
     */
    Action readAction(Keyboard* keyboard, uint8_t held_mask);

    /**
     * @brief Обробляє введення в однорядковому полі та скасування останньої зміни.
     *
     * @param[in,out] keyboard Віджет активної розкладки.
     * @param[in,out] field Поле вводу.
     * @param held_mask Бітова маска KeyMask поточно утримуваних кнопок.
     * @param filter Перевірка тексту й нового символу перед вставленням або nullptr без обмежень.
     * @return SUBMIT для підтвердження, CANCEL для виходу або NONE для продовження вводу.
     */
    Action handleDialog(Keyboard& keyboard, TextBox& field, uint8_t held_mask, Filter filter = nullptr);

    /**
     * @brief Перемикає розкладку або повертає символ активної клавіші.
     *
     * @param[in,out] keyboard Віджет клавіатури.
     * @return Символ UTF-8, керівний символ або порожній рядок після перемикання.
     */
    String readKey(Keyboard& keyboard);

  private:
    enum Modifier : uint8_t
    {
      MOD_NONE = 0,
      MOD_OK,
      MOD_BACK,
      MOD_R_UP,
      MOD_R_DOWN
    };

    Style _style;
    uint32_t _mod_start{0};
    uint32_t _last_nav_time{0};
    uint8_t _chord_dirs{0};
    Modifier _active_mod{MOD_NONE};
    Action _on_mod_release{Action::NONE};
    bool _mod_used{false};
    // shortcut: одне скасування в TextBox; для кількох кроків потрібна історія змін.
    bool _undo_insert{false};
    char _deleted_char[5]{};
    bool _ukrainian{false};
    bool _uppercase{false};
    bool _symbols{false};
    bool _multiline{false};

    /**
     * @brief Скидає стан вводу та розкладки, зберігаючи стиль.
     */
    void resetState();

    /**
     * @brief Перемикає регістр, зберігаючи позицію фокусу.
     *
     * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
     */
    void toggleCase(Keyboard* keyboard);

    /**
     * @brief Перемикає мову розкладки (EN/UA), зберігаючи позицію фокусу.
     *
     * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
     */
    void toggleLanguage(Keyboard* keyboard);

    /**
     * @brief Перемикає розкладку символів, зберігаючи позицію фокусу.
     *
     * @param[in,out] keyboard Поточний віджет або nullptr, якщо клавіатура прихована.
     */
    void toggleSymbols(Keyboard* keyboard);

    /**
     * @brief Створює віджет з активною розкладкою.
     *
     * @param id Ідентифікатор віджета.
     * @return Новий віджет клавіатури.
     */
    Keyboard* create(uint16_t id) const;

    /**
     * @brief Заповнює клавіатуру рядками поточної розкладки.
     *
     * @param[in,out] keyboard Віджет клавіатури.
     */
    void populate(Keyboard& keyboard) const;
  };
}  // namespace pixeler
