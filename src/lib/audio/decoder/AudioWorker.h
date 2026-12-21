#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "Audio.h"

class AudioWorker
{
public:
  AudioWorker() = default;
  ~AudioWorker();
  AudioWorker(const AudioWorker&) = delete;
  AudioWorker& operator=(const AudioWorker&) = delete;

  /**
   * @brief Ініціалізує аудіо та запускає його задачу на вибраному ядрі.
   *
   * @param core Номер ядра FreeRTOS.
   * @return true Якщо аудіо та задачу запущено; false при помилці.
   */
  bool begin(BaseType_t core);

  /**
   * @brief Підключає аудіопотік.
   *
   * @param host Адреса потоку.
   * @return true Якщо з'єднання встановлено; false при помилці.
   */
  bool connecttohost(const char* host);

  /**
   * @brief Відкриває аудіофайл.
   *
   * @param path Шлях до файлу.
   * @param cover Чи декодувати вбудовану обкладинку.
   * @return true Якщо файл відкрито; false при помилці.
   */
  bool connecttoFS(const char* path, bool cover = false);

  /**
   * @brief Змінює режим читання обкладинки в аудіозадачі.
   *
   * @param enabled Увімкнути пошук під час читання заголовка або звільнити обкладинку.
   */
  void setCoverEnabled(bool enabled);

  /**
   * @brief Обрізає готову обкладинку в аудіозадачі та звільняє оригінал.
   *
   * @param radius Радіус кола в пікселях.
   * @return Буфер RGB565 зі стороною 2 * radius для звільнення через free()
   * або nullptr, якщо обкладинка недоступна чи сталася помилка.
   */
  uint16_t* takeCircleCover(uint16_t radius);

  /**
   * @brief Перемикає паузу.
   *
   * @return true Якщо стан змінено; false якщо перемикання недоступне.
   */
  bool pauseResume();

  /**
   * @brief Зупиняє відтворення.
   *
   * @return Позиція у файлі в байтах або 0, якщо позиція недоступна.
   */
  uint32_t stopSong();

  /**
   * @brief Перемотує до заданого часу.
   *
   * @param seconds Позиція в секундах.
   * @return true Якщо перемотування заплановано; false якщо воно недоступне.
   */
  bool setAudioPlayPosition(uint16_t seconds);

  /**
   * @brief Перемотує від поточної позиції.
   *
   * @param seconds Зміщення в секундах.
   * @return true Якщо перемотування заплановано; false якщо воно недоступне.
   */
  bool setTimeOffset(int seconds);

  /**
   * @brief Встановлює гучність.
   *
   * @param volume Значення гучності.
   */
  void setVolume(uint8_t volume);

  /**
   * @brief Встановлює кількість кроків гучності.
   *
   * @param steps Кількість кроків.
   */
  void setVolumeSteps(uint8_t steps);

  /**
   * @brief Повертає максимальну гучність.
   *
   * @return Максимальне значення гучності.
   */
  uint8_t maxVolume();

  /**
   * @brief Перемикає монозвук.
   *
   * @param enabled Чи увімкнути монозвук.
   */
  void forceMono(bool enabled);

  /**
   * @brief Вмикає або вимикає еквалайзер.
   *
   * @param enabled Чи увімкнути еквалайзер.
   */
  void setEqualizerEnabled(bool enabled);

  /**
   * @brief Встановлює підсилення еквалайзера.
   *
   * @param low Низькі частоти в децибелах.
   * @param mid Середні частоти в децибелах.
   * @param high Високі частоти в децибелах.
   * @return true Якщо значення застосовано; false якщо вони некоректні.
   */
  bool setEqualizer(float low, float mid, float high);

  /**
   * @brief Повертає знімок стану відтворення.
   *
   * @return true Якщо аудіо відтворюється; false якщо ні.
   */
  bool isRunning();

  /**
   * @brief Повертає знімок тривалості треку.
   *
   * @return Тривалість у секундах або 0, якщо вона невідома.
   */
  uint32_t getAudioFileDuration();

  /**
   * @brief Повертає знімок позиції треку.
   *
   * @return Позиція в секундах.
   */
  uint32_t getAudioCurrentTime();

  /**
   * @brief Перевіряє наявність нової назви радіопотоку.
   *
   * @return true Якщо назва оновилася; false якщо оновлення немає.
   */
  bool hasNewStreamTitle();

  /**
   * @brief Повертає назву радіопотоку.
   *
   * @return Назва потоку або порожній рядок.
   */
  String getStreamTitle();

  /**
   * @brief Скидає ознаку оновлення назви радіопотоку.
   */
  void resetStreamTitleState();

  /**
   * @brief Вмикає або вимикає аналіз спектра.
   *
   * @param enabled Чи потрібен спектр.
   */
  void setSpectrumEnabled(bool enabled);

  /**
   * @brief Повертає останній обчислений спектр і задає підсилення наступних кадрів.
   *
   * @param[out] bands Масив із 16 значень спектра.
   * @param gain Загальне підсилення.
   * @param high_gain Підсилення високих частот.
   * @param low_gain Підсилення низьких частот.
   * @param mid_gain Підсилення середніх частот.
   * @return true Якщо спектр готовий; false якщо даних ще немає.
   */
  bool getSpectrum(uint8_t* bands, float gain, float high_gain, float low_gain, float mid_gain);

private:
  enum CommandType : uint8_t
  {
    INIT,
    CONNECT_HOST,
    CONNECT_FILE,
    SET_COVER_ENABLED,
    TAKE_CIRCLE_COVER,
    PAUSE_RESUME,
    STOP,
    SEEK_POSITION,
    SEEK_OFFSET,
    SET_VOLUME,
    SET_VOLUME_STEPS,
    SET_MONO,
    SET_EQUALIZER_ENABLED,
    SET_EQUALIZER,
    GET_STREAM_TITLE,
    RESET_STREAM_TITLE,
    SHUTDOWN
  };

  struct Command
  {
    CommandType type;
    const char* text{nullptr};
    String result_text;
    uint16_t* result_cover{nullptr};
    float values[3]{};
    int32_t value{0};
    uint32_t result{0};
  };

  /**
   * @brief Синхронно передає команду з потоку інтерфейсу аудіозадачі.
   *
   * @param[in,out] command Команда та її результат.
   * @return true Якщо команду виконано; false якщо задачу не запущено.
   */
  bool sendCommand(Command& command);

  /**
   * @brief Виконує команду в аудіозадачі.
   *
   * @param[in,out] command Команда та її результат.
   */
  void executeCommand(Command& command);

  /**
   * @brief Оновлює знімок аудіостанів для інтерфейсу.
   */
  void updateSnapshot();

  /**
   * @brief Виконує команди, відтворення та аналіз спектра.
   *
   * @param argument Вказівник на AudioWorker.
   */
  static void taskEntry(void* argument);

  Audio _audio;
  QueueHandle_t _commands{nullptr};
  SemaphoreHandle_t _command_done{nullptr};
  SemaphoreHandle_t _command_lock{nullptr};
  TaskHandle_t _task{nullptr};
  portMUX_TYPE _snapshot_lock = portMUX_INITIALIZER_UNLOCKED;
  uint32_t _duration{0};
  uint32_t _time{0};
  uint32_t _spectrum_generation{0};
  float _spectrum_gain{0.4f};
  float _spectrum_high{3.0f};
  float _spectrum_low{1.0f};
  float _spectrum_mid{1.0f};
  uint8_t _spectrum[16]{};
  uint8_t _max_volume{0};
  bool _running{false};
  bool _cover_ready{false};
  bool _new_stream_title{false};
  bool _spectrum_requested{false};
  bool _spectrum_valid{false};
  bool _initialized{false};
};
