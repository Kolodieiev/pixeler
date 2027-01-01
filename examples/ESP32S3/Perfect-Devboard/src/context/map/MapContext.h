/**
 * @file MapContext.h
 * @brief Контекст перегляду офлайн-мап на Perfect-Devboard.
 */
#pragma once

#include <vector>

#include "../KeyboardAdapter.h"
#include "context/IContext.h"
#include "lib/gps/GpsService.h"
#include "lib/gps/Neo6m.h"
#include "lib/map/MapController.h"
#include "lib/map/MapGenerator.h"
#include "lib/map/MapWidget.h"
#include "manager/file/FileExplorer.h"
#include "widget/menu/FixedMenu.h"
#include "widget/text/TextBox.h"

class MapContext final : public pixeler::IContext
{
public:
  /**
   * @brief Створює контекст мапи з GPS-приймачем.
   *
   */
  MapContext();
  ~MapContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  enum class MenuAction : uint8_t { NONE, BACK, SELECT };

  /**
   * @brief Переміщує фокус меню та опитує кнопки вибору й повернення.
   *
   * @return Вибір, повернення або NONE, якщо подальша дія не потрібна.
   */
  MenuAction readMenuAction();

  /** @brief Зупиняє GPS, очищує стан приймача та вимикає його живлення. */
  void stopGps();

  using StateHandler = void (MapContext::*)();

  enum WidgetID : uint8_t
  {
    ID_MAP = 1,
    ID_HEADER,
    ID_HINT,
    ID_MENU,
    ID_INPUT,
    ID_KEYBOARD,
    ID_ZOOM,
    ID_SATELLITES,
    ID_GPS_INDICATOR
  };

  enum MenuItemID : uint8_t
  {
    ITEM_FOLLOW = 1,
    ITEM_ZOOM_IN,
    ITEM_ZOOM_OUT,
    ITEM_COORDINATES,
    ITEM_MAPS,
    ITEM_LAYERS,
    ITEM_GPS,
    ITEM_TIME,
    ITEM_ADD_POINT,
    ITEM_POINTS,
    ITEM_CROSSHAIR,
    ITEM_ABOUT,
    ITEM_BACK
  };

  /**
   * @brief Показує мапу з поточними налаштуваннями.
   */
  void showMap();

  /**
   * @brief Ініціалізує налаштування та каталог мап після монтування карти пам'яті.
   *
   * @return true Якщо каталог мап доступний; false у разі помилки.
   */
  bool initializeStorage();

  /** @brief Обробляє керування мапою. */
  void handleMap();

  /** @brief Перемикає живлення та підсвітку дисплея. */
  void changeBackLight();

  /** @brief Оновлює інформацію про мапу та GPS. */
  void updateHeader();

  /** @brief Показує головне меню мапи. */
  void showMenu();

  /** @brief Обробляє головне меню мапи. */
  void handleMenu();

  /** @brief Показує поточну сторінку каталогу мап. */
  void showMaps();

  /** @brief Обробляє навігацію та вибір мапи. */
  void handleMaps();

  /** @brief Показує налаштування видимості шарів. */
  void showLayers();

  /** @brief Обробляє налаштування шарів. */
  void handleLayers();

  /**
   * @brief Показує екран введення координати.
   *
   * @param longitude true для довготи, false для широти.
   */
  void showCoordinateInput(bool longitude);

  /**
   * @brief Створює екран введення з клавіатурою.
   *
   * @param title Заголовок екрана.
   * @param input_hint Підказка поля введення.
   * @param controls_hint Підказка керування.
   */
  void showInput(const char* title, const char* input_hint, const char* controls_hint);

  /** @brief Обробляє введення координат. */
  void handleCoordinateInput();

  /** @brief Перевіряє координату і переходить до довготи або показує позицію. */
  void applyCoordinate();

  /**
   * @brief Показує повідомлення з можливістю повторної спроби або виходу.
   *
   * @param text Текст повідомлення.
   */
  void showMessage(const char* text);

  /** @brief Обробляє екран повідомлення. */
  void handleMessage();

  /** @brief Повертає кореневий шлях активного сховища (SD або USB). */
  const char* storageRoot() const;

  /** @brief Показує екран відсутності SD-карти з пропозицією підключити USB-диск. */
  void showNoSdCard();

  /** @brief Показує екран очікування підключення USB-диска. */
  void showUsbWait();

  /** @brief Обробляє введення на екрані відсутності SD-карти. */
  void handleNoSdInput();

  /** @brief Обробляє очікування підключення USB-диска. */
  void handleUsbWaitInput();

  /**
   * @brief Показує відомості про джерело мапи.
   *
   * @param from_open true при відкритті мапи, false при відкритті з меню.
   */
  void showAbout(bool from_open);

  /** @brief Обробляє екран відомостей про мапу. */
  void handleAbout();

  /** @brief Показує дату й час GPS. */
  void showTime();

  /** @brief Обробляє екран дати й часу. */
  void handleTime();

  /** @brief Оновлює відображення дати, часу та літнього часу. */
  void updateTime();

  /**
   * @brief Завантажує збережені точки мапи.
   *
   * @return true Якщо каталог точок доступний; false якщо його не вдалося відкрити.
   */
  bool loadPoints();

  /**
   * @brief Формує ім'я файла точки за її ідентифікатором.
   *
   * @param id Ідентифікатор точки.
   * @return Ім'я файла точки.
   */
  String pointFilename(uint8_t id) const;

  /** @brief Показує екран введення назви точки. */
  void showPointInput();

  /** @brief Обробляє введення та збереження точки. */
  void handlePointInput();

  /** @brief Зберігає названу точку та оновлює мапу. */
  void savePoint();

  /** @brief Показує збережені точки. */
  void showPoints();

  /** @brief Обробляє вибір точки. */
  void handlePoints();

  /** @brief Показує дії для вибраної точки. */
  void showPointActions();

  /** @brief Обробляє дії для вибраної точки. */
  void handlePointActions();

  /** @brief Показує підтвердження видалення точки. */
  void showPointDeleteConfirmation();

  /** @brief Обробляє підтвердження видалення точки. */
  void handlePointDeleteConfirmation();

  /** @brief Оновлює стан GPS і позицію мапи. */
  void pollGps();

  /**
   * @brief Відкриває вибрану мапу.
   *
   * @param name Ім'я файла в поточному каталозі.
   * @return true Якщо мапу відкрито; false у разі помилки.
   */
  bool openMap(const char* name);

  /**
   * @brief Перетворює текст координати на скінченне число.
   *
   * @param text Текст координати.
   * @param[out] result Результат перетворення.
   * @return true Якщо число коректне; false якщо текст некоректний.
   */
  bool parseCoordinate(const String& text, float& result) const;

  /**
   * @brief Створює та показує порожнє меню мапи.
   *
   * @return Вказівник на меню, яким володіє layout.
   */
  pixeler::FixedMenu* createMenu();

  /**
   * @brief Додає пункт меню мапи.
   *
   * @param menu Меню для додавання пункту.
   * @param id Ідентифікатор пункту.
   * @param text Текст пункту.
   * @param is_dir Чи показувати піктограму каталогу.
   * @param file_list Чи використовувати шрифт списку файлів.
   */
  void addMenuItem(pixeler::FixedMenu* menu, uint16_t id, const String& text, bool is_dir = false, bool file_list = false);

private:
  pixeler::Neo6m _gps_receiver;
  pixeler::GpsService _gps_service;
  pixeler::MapGenerator _generator;
  pixeler::MapController _controller{_generator};
  pixeler::FileExplorer _explorer;
  std::vector<pixeler::MapWidget::Point> _points;
  String _map_path;
  float _latitude_input{0.0f};
  StateHandler _state_handler{nullptr};
  pixeler::MapWidget* _map_widget{nullptr};
  pixeler::Label* _header{nullptr};
  pixeler::Label* _zoom_label{nullptr};
  pixeler::Label* _satellites_label{nullptr};
  pixeler::Label* _gps_indicator{nullptr};
  pixeler::Label* _footer{nullptr};
  pixeler::Label* _date_label{nullptr};
  pixeler::Label* _time_label{nullptr};
  pixeler::Label* _summer_time_label{nullptr};
  pixeler::FixedMenu* _menu{nullptr};
  pixeler::TextBox* _input_box{nullptr};
  pixeler::Keyboard* _keyboard{nullptr};
  unsigned long _gps_last_poll{0};
  unsigned long _about_started{0};
  size_t _map_page{0};
  uint32_t _info_revision{0};
  uint32_t _info_map_revision{0};
  uint32_t _new_point_x{0};
  uint32_t _new_point_y{0};
  KeyboardAdapter _input_keyboard;
  uint16_t _selected_point{0};
  uint8_t _satellites_used{0};
  uint8_t _brightness{0};
  bool _gps_enabled{true};
  bool _gps_active{false};
  bool _backlight_off{false};
  bool _editing_longitude{false};
  bool _gps_fix_active{false};
  bool _summer_time{false};
  bool _crosshair_visible{true};
  bool _points_available{false};
  bool _initial_zoom_set{false};
  bool _info_valid{false};
  bool _attribution_shown{false};
  bool _about_from_open{false};
  bool _storage_ready{false};
  bool _on_usb{false};
};
