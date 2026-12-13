#pragma once

#include <stdio.h>

#include "../InputKeyboard.h"
#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/TextArea.h"

using namespace pixeler;

class EditorContext : public IContext
{
public:
  /**
   * @brief Створює редактор і завантажує файл.
   *
   * @param path Шлях до файлу без точки монтування.
   */
  explicit EditorContext(const String& path);

  /** @brief Звільняє довідку, якщо вона відкрита. */
  ~EditorContext() override;

  /**
   * @brief Перевіряє, чи вдалося завантажити файл.
   *
   * @return true Якщо файл завантажено.
   * @return false Якщо файл не вдалося завантажити.
   */
  bool isReady() const;

protected:
  /**
   * @brief Дозволяє оновлення редактора на кожному такті.
   *
   * @return Завжди true, оскільки редактор не пропускає оновлень.
   */
  bool loop() override;

  /** @brief Обробляє кнопки та їх комбінації в активному режимі. */
  void update() override;

private:
  /**
   * @brief Завантажує текст відкритого файлу в редактор.
   */
  void loadFile();

  /**
   * @brief Створює меню редактора зі стандартними розмірами.
   */
  void createMenu();

  /**
   * @brief Додає пункт до меню кольорів або палітри.
   *
   * @param id Ідентифікатор пункту.
   * @param name Назва кольору або елемента підсвітки.
   * @param color Колір підпису у форматі RGB565.
   */
  void addColorItem(uint16_t id, const char* name, uint16_t color);

  using StateHandler = void (EditorContext::*)();

  enum class Action : uint8_t
  {
    NONE,
    CONFIRM,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    BACK
  };

  /**
   * @brief Зчитує одну дію та обробляє комбінації редагування.
   *
   * @param allow_chords Чи дозволені комбінації з утриманням OK.
   * @return Дія для поточного стану або NONE, якщо окремої дії немає.
   */
  Action readAction(bool allow_chords);

  /** @brief Обробляє переміщення курсора та відкриття клавіатури чи меню. */
  void handleCursorInput();

  /** @brief Обробляє навігацію, вибір клавіші та закриття клавіатури. */
  void handleKeyboardInput();

  /** @brief Обробляє навігацію сторінками меню. */
  void handleMenuInput();

  /** @brief Обробляє закриття довідки. */
  void handleShortcutsInput();

  enum MenuPage : uint8_t
  {
    MENU_MAIN,
    MENU_COLORS,
    MENU_PALETTE
  };

  /**
   * @brief Відкриває екранну клавіатуру з останньою розкладкою.
   */
  void showKeyboard();

  /**
   * @brief Обробляє вибрану клавішу екранної клавіатури.
   */
  void keyboardClick();

  /**
   * @brief Показує меню збереження та виходу.
   */
  void showMenu();

  /**
   * @brief Додає пункт повернення і показує сторінку вибору кольорів.
   *
   * @param page Сторінка підсвітки або палітри.
   */
  void showColorPage(MenuPage page);

  /** @brief Виконує команду вибраного пункту меню. */
  void selectMenuItem();

  /** @brief Повертається до попередньої сторінки меню або редактора. */
  void goBackInMenu();

  /**
   * @brief Закриває меню редактора.
   */
  void hideMenu();

  /**
   * @brief Показує список кольорів підсвітки.
   */
  void showColorMenu();

  /**
   * @brief Показує палітру для вибраного типу підсвітки.
   *
   * @param index Індекс типу підсвітки.
   */
  void showColorPalette(uint8_t index);

  /**
   * @brief Завантажує збережені кольори підсвітки.
   */
  void loadSyntaxColors();

  /**
   * @brief Застосовує колір до вибраного типу підсвітки.
   *
   * @param index Індекс типу підсвітки.
   * @param color Колір у форматі RGB565.
   */
  void applySyntaxColor(uint8_t index, uint16_t color);

  /**
   * @brief Показує довідку про комбінації клавіш.
   */
  void showShortcuts();

  /**
   * @brief Підбирає вільну пару імен поруч із вихідним файлом.
   *
   * @param[out] temp_path Шлях до тимчасового файлу.
   * @param[out] backup_path Шлях до резервної копії.
   * @return true, якщо обидва шляхи доступні, або false, якщо їх не вдалося підібрати.
   */
  bool findSavePaths(String& temp_path, String& backup_path) const;

  /**
   * @brief Записує текст зі збереженням початкового формату кінців рядків.
   *
   * @param[in,out] file Відкритий тимчасовий файл.
   * @return true, якщо всі байти записано, або false у разі помилки запису.
   */
  bool writeText(FILE* file) const;

  /**
   * @brief Зберігає текст у відкритий файл.
   *
   * @return true Якщо файл збережено.
   * @return false Якщо запис не вдався.
   */
  bool save();

private:
  const String _PATH;
  StateHandler _state_handler{&EditorContext::handleCursorInput};
  IWidgetContainer* _editor_container{nullptr};
  TextArea* _editor{nullptr};
  Keyboard* _keyboard{nullptr};
  FixedMenu* _menu{nullptr};
  Notification* _shortcuts{nullptr};
  unsigned long _left_move_time{0};
  InputKeyboard _input_keyboard;
  MenuPage _menu_page{MENU_MAIN};
  uint8_t _color_index{0};
  uint8_t _chord_buttons{0};
  bool _left_active{false};
  bool _ok_active{false};
  bool _shortcut_used{false};
  bool _suppress_back{false};
  bool _ready{false};
  bool _dirty{false};
  bool _crlf{false};
};
