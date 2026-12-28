#pragma once

#include "manager/SettingsManager.h"
#include "manager/file/FileExplorer.h"
#include "context/IContext.h"
#include "widget/menu/DynamicMenu.h"
#include "widget/menu/FixedMenu.h"
#include "widget/scrollbar/ScrollBar.h"

using namespace pixeler;

class ReaderContext : public IContext
{
public:
  /**
   * @brief Створює читалку та за потреби відкриває книгу.
   *
   * @param directory Абсолютний шлях до каталогу книги; порожній для звичайного запуску.
   * @param book Назва книги у вказаному каталозі.
   */
  explicit ReaderContext(const String& directory = String(), const String& book = String());
  ~ReaderContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_F_MENU = 1,
    ID_D_MENU,
    ID_SCROLL,
    ID_BOOK_MENU,
    ID_PROGRESS,
    ID_PAGE_LBL,
    ID_PROGRESS_LBL,
    ID_MSG_LBL
  };

  using StateHandler = void (ReaderContext::*)();
  enum class Action : uint8_t
  {
    NONE,
    OPEN_MENU,
    EXIT,
    UP,
    DOWN,
    NEXT,
    PREVIOUS,
    SELECT,
    BACK
  };

  /**
   * @brief Опитує кнопки в порядку пріоритету.
   *
   * @return Перша активна дія або Action::NONE.
   */
  Action readAction();

  /** @brief Обробляє список книг. */
  void handleBooks();

  /** @brief Обробляє контекстне меню книги. */
  void handleMenu();

  /** @brief Обробляє читання сторінки. */
  void handleReading();

  /** @brief Перевіряє завершення індексації або скасовує її. */
  void handleLoading();

  /** @brief Чекає на зупинку індексації. */
  void handleCanceling();

  /** @brief Обробляє вихід з екрана помилки SD. */
  void handleStorageError();

  enum BookMenuItemId : uint8_t
  {
    ID_ITEM_DEL = 1,
    ID_CONT_ITEM,
  };
  //
  /** @brief Відкриває вибраний каталог або книгу. */
  void selectBook();

  /** @brief Виконує вибрану дію над книгою. */
  void selectMenuItem();

  /** @brief Перемикає керування яскравістю. */
  void toggleBrightnessEdit();

  /** @brief Зберігає позицію та повертає список книг. */
  void leaveBook();

  /** @brief Повертається до батьківського каталогу або головного меню. */
  void openParent();

  void savePref();
  //
  //
  /**
   * @brief Індексує кореневий каталог і показує його вміст.
   */
  void showRootBooks();
  //
  void showBooksListTmpl();
  void fillBooks(uint16_t pos = 0);
  void makeBooksItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size);
  //
  void showContextMenuTmpl();
  void hideContextMenu();
  //
  void showLoadBookTmpl();
  void openBook(bool continue_reading = false);
  //
  void showSDErrTmpl();
  void showUsbWaitTmpl();
  void showReadTmpl();
  void initStorage(const String& directory = emptyString, const String& book = emptyString);
  void handleUsbWait();
  const char* storageRoot() const;
  //
  void updateReadProgress();
  void updateBookPos();
  //
  void indexDirs();
  bool indexBooks();
  //
  void handleNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);
  //
  void handlePrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id);
  static void onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);
  //
  static String getBookPath(const char* dirname, const char* book_name);
  void loadBookPage(bool is_back_read = false, bool is_first_read = false);

  static void createBookPagesTask(void* params);
  size_t placeUniMultiline(const char* str, uint16_t rows, uint16_t chars_per_line);

  void cancelBookLoad();

  /**
   * @brief Перевіряє стан фонової індексації.
   *
   * @return true, якщо задача ще працює; false, якщо вона завершила роботу з контекстом.
   */
  bool isBookLoading();

private:
  String _dirname;
  String _book_name;

  char* _bytes_buff{nullptr};

  struct BookPage
  {
    uint32_t start_seek_pos;
    uint32_t bytes_to_read;
  };

  FileExplorer _explorer;
  const std::vector<FileInfo>& _books{_explorer.getEntries()};
  std::vector<BookPage> _pages;

  //
  Label* _progress_lbl;
  Label* _page;
  ScrollBar* _scrollbar;
  FixedMenu* _context_menu;
  DynamicMenu* _books_list_menu;

  size_t _cur_book_page{0};
  portMUX_TYPE _book_task_lock = portMUX_INITIALIZER_UNLOCKED;

  uint16_t _book_pos{0};
  //
  StateHandler _state_handler{&ReaderContext::handleBooks};

  uint8_t _old_brightness;
  uint8_t _brightness;

  bool _need_load_book{false};
  bool _is_book_loading{false};
  bool _brightness_edit_en{true};
  bool _on_usb{false};
};
