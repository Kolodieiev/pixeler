#pragma once

#include <vector>

#include "context/IContext.h"
#include "widget/menu/FixedMenu.h"

#ifndef FM_USE_TEA5767
#define FM_USE_TEA5767 0
#endif

#if FM_USE_TEA5767
#include "lib/receiver/Tea5767/Tea5767.h"
#else
#include "lib/receiver/rda5807m/Rda5807m.h"
#endif

using namespace pixeler;

class FmContext : public IContext
{
public:
  FmContext();
  ~FmContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  enum Operation : uint8_t
  {
    OP_IDLE,
    OP_TUNE,
    OP_SEARCH,
    OP_SCAN_TUNE,
    OP_SCAN_SEARCH
  };

  /**
   * @brief Створює віджети екрана приймача.
   *
   */
  void createLayout();

  /**
   * @brief Відображає список збережених станцій.
   *
   */
  void showStations();

  /**
   * @brief Зчитує з карти останній коректний список станцій.
   *
   */
  void loadStations();

  /**
   * @brief Зберігає результати сканування в резервний слот.
   *
   * @return true Якщо список записано й перевірено. false - інакше.
   */
  bool saveStations();

  /**
   * @brief Перевіряє та розбирає один файл списку станцій.
   *
   * @param filename Ім'я файлу в каталозі FM-налаштувань.
   * @param[out] stations Прочитані частоти.
   * @param[out] revision Версія списку.
   * @return true Якщо файл коректний. false - інакше.
   */
  bool readStations(const char* filename, std::vector<uint32_t>& stations, uint32_t& revision) const;

  /**
   * @brief Розпочинає сканування всього діапазону.
   *
   */
  void startScan();

  /**
   * @brief Завершує сканування зі збереженням або скасовує результати.
   *
   * @param success true після досягнення кінця діапазону.
   */
  void finishScan(bool success);

  /**
   * @brief Запускає налаштування на вказану частоту.
   *
   * @param frequency_khz Частота в кГц.
   * @param operation Тип операції.
   * @return true Якщо налаштування розпочато. false - інакше.
   */
  bool tune(uint32_t frequency_khz, Operation operation);

  /**
   * @brief Запускає приймач і налаштування початкової частоти.
   *
   * @return true Якщо запуск успішний. false - інакше.
   */
  bool beginReceiver();

  /**
   * @brief Зчитує стан приймача та обробляє завершення операцій.
   *
   */
  void updateReceiver();

  /**
   * @brief Налаштовує сусідній канал у вибраному напрямку.
   *
   * @param upwards true для збільшення частоти.
   */
  void stepFrequency(bool upwards);

  /**
   * @brief Запускає пошук станції.
   *
   * @param upwards true для пошуку вгору.
   */
  void startSearch(bool upwards);

  /**
   * @brief Оновлює відображення частоти.
   *
   */
  void updateFrequency();

  /**
   * @brief Перемикає живлення дисплея і блокування кнопок.
   *
   */
  void toggleDisplay();

#if !FM_USE_TEA5767
  /**
   * @brief Змінює гучність приймача.
   *
   * @param upwards true для збільшення гучності.
   */
  void changeVolume(bool upwards);

  /**
   * @brief Оновлює текстові поля RDS.
   *
   */
  void updateRds();
#endif

#if FM_USE_TEA5767
  Tea5767 _receiver;
  Tea5767::Settings _settings;
#else
  Rda5807m _receiver;
#endif
  Label* _frequency_label{nullptr};
  Label* _status_label{nullptr};
  Label* _signal_label{nullptr};
  FixedMenu* _stations_menu{nullptr};
#if !FM_USE_TEA5767
  Label* _volume_label{nullptr};
  Label* _station_label{nullptr};
  Label* _title_label{nullptr};
  Label* _artist_label{nullptr};
  Label* _text_label{nullptr};
#endif
  uint32_t _frequency_khz{99500u};
  uint32_t _last_poll{0};
  uint32_t _operation_start{0};
  uint32_t _revision{0};
  std::vector<uint32_t> _stations;
  std::vector<uint32_t> _scan_stations;
  Operation _operation{OP_IDLE};
  uint8_t _brightness{100};
#if !FM_USE_TEA5767
  uint8_t _volume{8};
#endif
  bool _ready{false};
  bool _muted{false};
  bool _display_off{false};
  bool _showing_stations{false};
  bool _scan_active{false};
  bool _slot_b{false};
};
