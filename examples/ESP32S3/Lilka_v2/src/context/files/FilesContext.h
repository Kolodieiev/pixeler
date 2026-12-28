#pragma once

#include "../InputKeyboard.h"
#include "lib/lua/context/LuaContext.h"
#include "lib/server/file/FileServer.h"
#include "manager/FileManager.h"
#include "manager/file/FileExplorer.h"
#include "manager/res/ImageResource.h"
#include "widget/image/Image.h"
#include "widget/menu/DynamicMenu.h"
#include "widget/menu/FixedMenu.h"
#include "widget/notification/Notification.h"
#include "widget/progress/ProgressBar.h"
#include "widget/scrollbar/ScrollBar.h"
#include "widget/text/TextBox.h"

using namespace pixeler;

class EditorContext;

class FilesContext : public IContext
{
public:
  /** @brief Відкриває корінь SD-карти або показує помилку доступу. */
  FilesContext();

  /** @brief Звільняє ресурси контексту. */
  ~FilesContext() override;

protected:
  /**
   * @brief Передає керування активному редактору або скрипту.
   *
   * @return true для оновлення менеджера, false під час роботи вкладеного контексту.
   */
  bool loop() override;

  /** @brief Викликає обробник активного екрана. */
  void update() override;

private:
  enum WidgetId : uint8_t
  {
    ID_SCROLLBAR = 1,
    ID_DYNAMIC_MENU,
    ID_CNTXT_MENU,
    ID_KEYBOARD,
    ID_DIALOG_TXT,
    ID_MSG_LBL,
    ID_PROGRESS,
    ID_QR_IMG,
    ID_QR_LBL,
    ID_SIZE_TITLE_LBL,
    ID_SIZE_LBL,
    ID_FILE_POS_LBL,
    ID_CONTEXT_SCROLLBAR,
    ID_USB_HEADER_LBL,
    ID_USB_SUB_LBL,
    ID_USB_HINT_LBL,
  };

  enum ItemId : uint8_t
  {
    ID_ITEM_UPDATE = 1,
    ID_ITEM_PASTE,
    ID_ITEM_MOVE,
    ID_ITEM_COPY,
    ID_ITEM_REMOVE,
    ID_ITEM_WIPE,
    ID_ITEM_NEW_DIR,
    ID_ITEM_NEW_FILE,
    ID_ITEM_EXECUTE,
    ID_ITEM_SET_WALLPP,
    ID_ITEM_RENAME,
    ID_ITEM_IMPORT,
    ID_ITEM_BACK_IMPORT,
    ID_ITEM_EXPORT,
    ID_ITEM_READ,
    ID_ITEM_JME,
    ID_ITEM_PLAY_DIR,
    ID_ITEM_SETTINGS,
    ID_ITEM_SHOW_HIDDEN,
    ID_ITEM_USB_STORAGE,
    ID_ITEM_USB_EJECT,
    ID_ITEM_CARD_READER,
  };

  using StateHandler = void (FilesContext::*)();

  enum class Action : uint8_t
  {
    NONE,
    HOLD_OK,
    HOLD_BACK,
    UP,
    DOWN,
    RIGHT,
    LEFT,
    OK,
    BACK
  };

  /**
   * @brief Зчитує кнопки у порядку їх пріоритету.
   *
   * @return Перша доступна дія або NONE за відсутності вводу.
   */
  Action readAction() const;

  /** @brief Обробляє переміщення списком і відкриття файлів. */
  void handleNavigationInput();

  /** @brief Обробляє навігацію контекстним меню. */
  void handleMenuInput();

  /** @brief Виконує вибрану команду контекстного меню. */
  void selectMenuItem();

  /** @brief Обробляє зміну налаштувань і повернення до списку. */
  void handleSettingsInput();

  /** @brief Обробляє введення імені, підтвердження та скасування. */
  void handleDialogInput();

  /** @brief Закриває повідомлення скрипту за натисканням OK. */
  void handleNotificationInput();

  /** @brief Повертається до вибраного файлу після перегляду. */
  void handlePreviewInput();

  /** @brief Зупиняє сервер за натисканням BACK. */
  void handleServerInput();

  /** @brief Повертається до головного меню з екрана помилки SD. */
  void handleSdErrorInput();

  /** @brief Обробляє скасування та оновлює повідомлення файлової операції. */
  void handleTaskInput();

  /** @brief Очікує монтування USB-накопичувача або скасування за BACK. */
  void handleUsbWaitInput();

  /** @brief Обробляє вихід із режиму USB-кардрідера за натисканням BACK. */
  void handleCardReaderInput();

  /** @brief Перемикає провідник на примонтований USB-накопичувач. */
  void openUsbStorage();

  /** @brief Перемикає провідник на внутрішню SD-карту. */
  void openSdStorage();

  /**
   * @brief Показує оформлений екран стану USB (кардрідер або очікування накопичувача).
   *
   * @param title Заголовок екрана.
   * @param status Текст поточного стану в центральній картці.
   * @param subtitle Додаткове пояснення під карткою або порожній рядок.
   * @param hint Підказка керування внизу екрана.
   * @param accent_color Колір рамки й акценту картки (RGB565).
   * @param handler Обробник вводу для активного стану.
   */
  void showUsbStatusTmpl(const char* title, const char* status, const char* subtitle, const char* hint, uint16_t accent_color, StateHandler handler);

  /**
   * @brief Оновлює текст і кольоровий акцент екрана стану USB.
   *
   * @param status Основний текст картки.
   * @param subtitle Пояснення під карткою.
   * @param hint Нижня підказка керування.
   * @param accent_color Колір рамки та тексту картки (RGB565).
   */
  void updateUsbStatus(const char* status, const char* subtitle, const char* hint, uint16_t accent_color);

  /** @brief Показує екран очікування підключення USB-накопичувача. */
  void showUsbWaitTmpl();

  /** @brief Запускає режим USB-кардрідера та показує екран стану. */
  void startCardReader();

  /** @brief Безпечно відмонтовує USB-накопичувач і вимикає MSC Host. */
  void ejectUsbStorage();

  /** @brief Створює екран списку з інформацією про файл. */
  void showFilesTmpl();

  /** @brief Показує індикатор копіювання. */
  void showCopyingTmpl();

  /** @brief Показує екран підтвердження видалення або затирання. */
  void showConfirmRemoveTmpl(ItemId command);

  /** @brief Обробляє підтвердження або скасування видалення/затирання. */
  void handleConfirmRemoveInput();

  /**
   * @brief Показує повідомлення про видалення або скасування.
   *
   * @param message Текст стану операції.
   */
  void showTaskMessage(const char* message);

  /** @brief Показує помилку доступу до SD-карти. */
  void showSDErrTmpl();

  /**
   * @brief Показує адресу сервера і QR-код.
   *
   * @param address Адреса запущеного сервера.
   */
  void showServerTmpl(const String& address);

  /** @brief Формує меню доступних команд. */
  void showContextMenu();

  /**
   * @brief Додає команди для вибраного файлу чи каталогу.
   *
   * @param entry Вибраний запис каталогу.
   */
  void addEntryCommands(const FileInfo& entry);

  /**
   * @brief Додає стандартний пункт контекстного меню.
   *
   * @param id Ідентифікатор пункту.
   * @param text Текст пункту.
   */
  void addContextMenuItem(uint16_t id, const char* text);

  /** @brief Закриває меню і відновлює навігацію. */
  void hideContextMenu();

  /**
   * @brief Відкриває налаштування файлового менеджера.
   */
  void showSettings();

  /**
   * @brief Відкриває діалог створення або перейменування файлу чи каталогу.
   *
   * @param command Команда контекстного меню.
   */
  void showDialog(ItemId command);

  /** @brief Вставляє підготовлений файл або каталог. */
  void pasteFile();

  /**
   * @brief Підписується на події менеджера лише на час копіювання або видалення.
   *
   * @param command Операція, яку потрібно запустити.
   */
  void startFileTask(ItemId command);

  /** @brief Оновлює розмір і позицію вибраного файлу. */
  void updateFileInfo();

  /** @brief Повертається до батьківського каталогу або головного меню. */
  void openParentDirectory();

  /**
   * @brief Знаходить позицію запису для відновлення фокуса після зміни списку.
   *
   * @param name Ім'я попередньо вибраного запису.
   * @param fallback Позиція на випадок відсутності запису.
   * @return Індекс запису або запасна позиція.
   */
  uint16_t findEntryPosition(const String& name, uint16_t fallback) const;

  /** @brief Повторно читає поточний каталог. */
  void indexCurDir();

  /**
   * @brief Заповнює сторінку списку та відновлює фокус.
   *
   * @param file_pos Позиція запису від нуля.
   */
  void fillFilesTmpl(uint16_t file_pos = 0);

  /**
   * @brief Формує сторінку пунктів файлового меню.
   *
   * @param[out] items Пункти сторінки.
   * @param file_pos Індекс першого запису.
   * @param size Максимальна кількість пунктів.
   */
  void makeMenuFilesItems(std::vector<MenuItem*>& items, uint16_t file_pos, uint8_t size);

  /**
   * @brief Запускає обмін файлами в поточному каталозі.
   *
   * @param mode Режим передавання чи приймання.
   * @param in_back Чи працювати без екрана QR-коду.
   */
  void startFileServer(FileServer::ServerMode mode, bool in_back = false);

  /**
   * @brief Відновлює список після завершення операції.
   *
   * @param result Результат файлової операції.
   */
  void finishTaskState(bool result);

  /**
   * @brief Завантажує наступну сторінку.
   *
   * @param[out] items Пункти сторінки.
   * @param size Кількість пунктів.
   * @param cur_id Ідентифікатор останнього видимого запису.
   * @param[in,out] arg Контекст файлового менеджера.
   */
  static void onNextItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);

  /**
   * @brief Завантажує попередню сторінку.
   *
   * @param[out] items Пункти сторінки.
   * @param size Кількість пунктів.
   * @param cur_id Ідентифікатор першого видимого запису.
   * @param[in,out] arg Контекст файлового менеджера.
   */
  static void onPrevItemsLoad(std::vector<MenuItem*>& items, uint8_t size, uint16_t cur_id, void* arg);
  /**
   * @brief Показує коротке повідомлення про результат операції.
   *
   * @param result Ознака успіху.
   */
  void showResultToast(bool result);
  /**
   * @brief Відкриває повідомлення від скрипту Lua.
   *
   * @param message Текст повідомлення.
   */
  void showScriptMessage(const String& message);

  /** @brief Завантажує і запускає вибраний Lua-скрипт. */
  void executeScript();

  /** @brief Зберігає шлях до зображення для шпалер. */
  void saveWallpaperSettings();

  /**
   * @brief Відкриває попередній перегляд вибраного зображення.
   *
   * @param path Шлях до зображення.
   */
  void showImagePreview(const String& path);

  /**
   * @brief Відкриває вибраний файл у відповідному переглядачі або редакторі.
   */
  void openSelectedFile();

private:
  FileServer _server;

  StateHandler _state_handler{&FilesContext::handleNavigationInput};
  String _source_path;
  String _source_name;
  String _old_name;
  String _confirm_name;
  String _settings_selected_name;
  FileExplorer _explorer;
  const std::vector<FileInfo>& _files{_explorer.getEntries()};
  std::vector<uint16_t> _dir_positions;

  LuaContext* _lua_context{nullptr};
  EditorContext* _editor_context{nullptr};
  Notification* _script_notice{nullptr};
  Image* _ico_audio{nullptr};
  Image* _ico_txt{nullptr};
  Image* _ico_img{nullptr};
  Image* _ico_jar{nullptr};
  Label* _msg_lbl{nullptr};
  Label* _usb_sub_lbl{nullptr};
  Label* _usb_hint_lbl{nullptr};
  uint16_t* _qr_img_buff{nullptr};
  FixedMenu* _context_menu{nullptr};
  FixedMenu* _settings_menu{nullptr};
  ScrollBar* _context_scrollbar{nullptr};
  ScrollBar* _scrollbar{nullptr};
  ProgressBar* _task_progress_bar{nullptr};
  DynamicMenu* _files_list{nullptr};
  Image* _dir_img{nullptr};
  ImageResource* _preview_resource{nullptr};
  Keyboard* _keyboard{nullptr};
  TextBox* _dialog_txt{nullptr};
  Label* _file_size_lbl{nullptr};
  Label* _file_pos_lbl{nullptr};

  unsigned long _upd_msg_time{0};
  uint16_t _remove_pos{0};
  uint16_t _confirm_pos{0};
  uint16_t _preview_file_pos{0};

  ItemId _dialog_command{ID_ITEM_NEW_DIR};
  ItemId _transfer_command{ID_ITEM_COPY};
  ItemId _confirm_command{ID_ITEM_REMOVE};
  uint8_t _upd_counter{0};
  InputKeyboard _input_keyboard;
  bool _canceling{false};
  bool _removal_pending{false};
  bool _on_usb{false};
  bool _keep_usb_host{false};
  bool _card_ejected_shown{false};
  bool _card_exit_confirm{false};
};
