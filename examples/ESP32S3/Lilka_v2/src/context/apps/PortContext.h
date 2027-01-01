#pragma once

#include "../KeyboardAdapter.h"
#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

class PortContext final : public pixeler::IContext
{
public:
  enum Mode : uint8_t
  {
    I2C_SCANNER,
    UART_MONITOR
  };

  /**
   * @brief Відкриває сканер I2C або монітор Serial1.
   *
   * @param mode Режим роботи застосунку.
   */
  explicit PortContext(Mode mode);
  ~PortContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  enum Item : uint8_t
  {
    PORT = 1,
    FIRST_PIN,
    SECOND_PIN,
    RATE,
    ECHO,
    EXPORT
  };

  enum Screen : uint8_t
  {
    MAIN,
    SETTINGS,
    FILENAME
  };

  struct Config
  {
    uint32_t rate;
    uint8_t first_pin;
    uint8_t second_pin;
    uint8_t port;
  };

  /** @brief Відновлює параметри вибраного застосунку з SD. */
  void loadConfig();

  /** @brief Застосовує зміни та зберігає їх за наявності SD. */
  void applyConfig();

  /**
   * @brief Створює екран із заголовком, підказкою та, за потреби, списком.
   *
   * @param screen Екран для відображення.
   */
  void showScreen(Screen screen);

  /**
   * @brief Формує підпис пункту налаштувань.
   *
   * @param id Ідентифікатор пункту.
   * @return Назва дії або параметр із поточним значенням.
   */
  String itemText(uint16_t id) const;

  /** @brief Обробляє зміну параметрів та вибір дії. */
  void handleSettings();

  /** @brief Перемикає режим редагування поточного пункту налаштувань. */
  void toggleEditItem();

  /** @brief Сканує шину й заповнює список адрес. */
  void scan();

  /** @brief Відкриває Serial1 із поточними параметрами. */
  void startUart();

  /**
   * @brief Індексує сторінки під час приймання та вилучає перезаписані межі.
   *
   * @param received Кількість нових байтів у буфері.
   */
  void indexPages(size_t received);

  /** @brief Гортає історію та відновлює стеження за кінцем буфера. */
  void handlePages();

  /** @brief Виводить вибрану сторінку тексту та її номер. */
  void renderPage();

  /** @brief Перевіряє повернення тестової послідовності з TX на RX. */
  void testEcho();

  /** @brief Обробляє введення імені файла для збереження буфера. */
  void handleFilename();

  /**
   * @brief Записує кеш від найстарішого байта до найновішого без перезапису файла.
   *
   * @param path Повний шлях на SD.
   * @return true Якщо запис і закриття успішні, false у разі помилки.
   */
  bool saveBuffer(const char* path) const;

  KeyboardAdapter _input_keyboard;
  pixeler::Keyboard* _keyboard{nullptr};
  pixeler::TextBox* _filename{nullptr};
  pixeler::FixedMenu* _menu{nullptr};
  pixeler::ScrollBar* _scrollbar{nullptr};
  pixeler::Label* _page{nullptr};
  pixeler::Label* _footer{nullptr};
  uint8_t* _cache{nullptr};
  uint16_t* _page_starts{nullptr};
  size_t _head{0};
  size_t _size{0};
  uint32_t _last_draw{0};
  Config _config;
  uint16_t _first_page{0};
  uint16_t _page_count{1};
  uint16_t _view_page{0};
  uint8_t _row{0};
  uint8_t _column{0};
  uint8_t _utf8_remaining{0};
  bool _previous_cr{false};
  const Mode _MODE;
  Screen _screen{MAIN};
  bool _uart_started{false};
  bool _dirty{false};
  bool _changed{false};
  bool _editing{false};
};
