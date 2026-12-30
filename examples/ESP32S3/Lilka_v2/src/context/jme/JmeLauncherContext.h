#pragma once

#include "lib/jme/context/JmeContext.h"
#include "manager/file/FileExplorer.h"
#include "widget/menu/DynamicMenu.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class JmeLauncherContext : public IContext
{
public:
  /**
   * @brief Відкриває каталог останньої гри або корінь карти пам'яті.
   *
   * @param directory Каталог гри або порожній рядок для відновлення останнього вибору.
   * @param jar Назва JAR для відкриття параметрів запуску.
   */
  explicit JmeLauncherContext(const String& directory = String(), const String& jar = String());
  ~JmeLauncherContext() override = default;

protected:
  /**
   * @brief Передає керування запущеній грі та повертає список після виходу.
   *
   * @return true для оновлення каталогу, false під час виконання MIDlet.
   */
  bool loop() override;

  /** @brief Обробляє навігацію каталогами та виклик налаштувань. */
  void update() override;

private:
  struct Preferences
  {
    uint8_t screen{0};
    uint8_t heap_mib{4};
    uint8_t volume{50};
    uint8_t frame_delay_ms{0};
    uint8_t reserved{0};
    uint8_t encoding{0};
  };

  /**
   * @brief Формує одну сторінку без створення віджетів решти каталогу.
   *
   * @param[out] items Пункти сторінки.
   * @param first Початкова позиція.
   * @param count Максимальна кількість пунктів.
   */
  void makeItems(std::vector<MenuItem*>& items, uint16_t first, uint16_t count) const;

  /**
   * @brief Оновлює список і відновлює фокус за назвою.
   *
   * @param selected Назва файлу або каталогу, порожня для першого пункту.
   */
  void fillList(const String& selected);

  /** @brief Відкриває вибраний каталог або параметри запуску JAR. */
  void selectEntry();

  /** @brief Передає підтверджені параметри й вибраний файл бібліотечному контексту. */
  void startGame();

  /** @brief Відкриває меню параметрів наступного сеансу VM. */
  void showSettings();

  /** @brief Виводить поточні значення параметрів. */
  void updateLabels();

  /** @brief Обробляє вибір, зміну, збереження і скасування параметрів. */
  void handleSettings();

  FileExplorer _explorer;
  std::unique_ptr<JmeContext> _game;
  DynamicMenu* _list{nullptr};
  ScrollBar* _scroll{nullptr};
  FixedMenu* _settings{nullptr};
  Label* _footer{nullptr};
  Label* _screen_label{nullptr};
  Label* _heap_label{nullptr};
  Label* _volume_label{nullptr};
  Label* _delay_label{nullptr};
  Label* _encoding_label{nullptr};
  Preferences _prefs{};
  Preferences _draft{};
  String _jar_path;
  bool _wait_back_release{false};
};
