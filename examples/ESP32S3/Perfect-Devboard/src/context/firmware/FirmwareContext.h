#pragma once

#include <esp_ota_ops.h>
#include <stdio.h>

#include "context/IContext.h"
#include "manager/file/FileExplorer.h"
#include "widget/menu/FixedMenu.h"
#include "widget/progress/ProgressBar.h"

using namespace pixeler;

class FirmwareContext : public IContext
{
public:
  /** @brief Відкриває останній каталог та перевіряє альтернативну прошивку. */
  FirmwareContext();

  /** @brief Звільняє ресурси незавершеного запису. */
  ~FirmwareContext() override;

protected:
  /**
   * @brief Дозволяє обробку чергового такту інтерфейсу.
   *
   * @return Завжди true, оскільки всі стани потребують оновлення.
   */
  bool loop() override;

  /** @brief Викликає обробник активного екрана. */
  void update() override;

private:
  using StateHandler = void (FirmwareContext::*)();

  enum class MenuAction : uint8_t
  {
    NONE,
    BACK,
    SELECT
  };

  /**
   * @brief Переміщує фокус або повертає команду активного меню.
   *
   * @return BACK чи SELECT для переходу, NONE за відсутності команди.
   */
  MenuAction readMenuAction();

  /** @brief Обробляє навігацію каталогами та вибір прошивки. */
  void handleFilesInput();

  /** @brief Обробляє екран відсутності SD-карти з можливістю запуску USB-диска. */
  void handleNoSdInput();

  /** @brief Очікує підключення USB-накопичувача або скасування. */
  void handleUsbWaitInput();

  /** @brief Показує оформлений екран відсутності SD-карти. */
  void showNoSdCard();

  /** @brief Показує екран очікування підключення USB-накопичувача. */
  void showUsbWait();

  /** @brief Відкриває корінь зовнішнього USB-накопичувача. */
  void openUsbStorage();

  /** @brief Обробляє вибір способу встановлення. */
  void handleInstallInput();

  /** @brief Обробляє скасування або записує черговий блок прошивки. */
  void handleWriting();

  /**
   * @brief Показує каталог прошивок і доступну альтернативну прошивку.
   */
  void showFiles();

  /**
   * @brief Показує варіанти встановлення вибраної прошивки.
   */
  void showInstallMenu();

  /**
   * @brief Показує перебіг запису прошивки.
   */
  void showProgress();

  /**
   * @brief Готує запис прошивки в неактивний розділ.
   *
   * @param primary Чи зробити прошивку основною після запису.
   */
  void startWriting(bool primary);

  /**
   * @brief Перевіряє записаний образ і застосовує вибраний спосіб встановлення.
   */
  void completeInstallation();

  /**
   * @brief Зберігає дані для перевірки та запуску додаткової прошивки.
   *
   * @return true, якщо всі дані записано, false у разі помилки SHA-256 або NVS.
   */
  bool saveAlternative() const;

  /**
   * @brief Звільняє ресурси запису, повертає до списку та показує результат.
   * Якщо запис не розпочався, повторно перевіряє збережений образ перед показом у меню.
   *
   * @param message Повідомлення для користувача.
   */
  void finishWriting(const char* message);

  /**
   * @brief Скасовує незавершений OTA-запис і звільняє його ресурси.
   */
  void releaseWritingResources();

  /**
   * @brief Перевіряє та запускає альтернативну прошивку.
   */
  void bootAlternative();

  /**
   * @brief Завантажує та перевіряє дані альтернативної прошивки.
   *
   * @return Перевірений розділ або nullptr, якщо дані відсутні чи не пройшли перевірку.
   */
  const esp_partition_t* loadAlternative();

  StateHandler _state_handler{&FirmwareContext::handleFilesInput};
  FileExplorer _explorer;
  String _selected_name;
  String _alternative_name;
  FixedMenu* _menu{nullptr};
  ProgressBar* _progress{nullptr};
  FILE* _file{nullptr};
  const esp_partition_t* _target{nullptr};
  esp_ota_handle_t _ota_handle{0};
  uint8_t* _buffer{nullptr};
  uint32_t _file_size{0};
  uint32_t _written{0};
  bool _ota_active{false};
  bool _primary{false};
  bool _on_usb{false};
};
