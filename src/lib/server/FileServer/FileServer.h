/**
 * @file FileServer.h
 * @brief Бібліотека файлового сервера
 * @details Підтримує режим завантаження файлів в заданий каталог,
 * режим вивантаження файлів з вказаного каталогу та
 * режим вивантаження одного вказаного файлу.
 * Запускається в окремій задачі на 0-вому ядрі МК.
 */
#pragma once

#include <stdint.h>
#include <freertos/FreeRTOS.h>

#include <atomic>
#include <vector>

#include "../HttpServer/HttpServer.h"
#include "manager/FileManager.h"
#include "manager/file/FileStream.h"

namespace pixeler
{
  class FileServer
  {
  public:
    enum ServerMode : uint8_t
    {
      SERVER_MODE_RECEIVE = 0,
      SERVER_MODE_SEND,
      SERVER_MODE_SEND_FILE
    };

    FileServer();
    ~FileServer();

    FileServer(const FileServer&) = delete;
    FileServer& operator=(const FileServer&) = delete;
    FileServer(FileServer&&) = delete;
    FileServer& operator=(FileServer&&) = delete;

    /**
     * @brief Запускає файловий сервер з раніше налаштованими параметрами.
     * Якщо встановлено з'єднання з маршрутизатором, сервер буде запущено на виділеному IP.
     * Якщо з'єднання не встановлено раніше, буде створено точку доступу із заданими налаштуваннями.
     *
     * @param server_path Ім'я каталогу або файлу, для якого буде запущено файловий сервер.
     * @param mode Режим, в якому буде запущено файловий сервер. Може мати значення SERVER_MODE_SEND/SERVER_MODE_SEND_FILE/SERVER_MODE_RECEIVE.
     * @return true - Якщо файловий сервер успішно запущено.
     * @return false - Інакше.
     */
    bool begin(const char* server_path, ServerMode mode);

    /**
     * @brief Зупиняє файловий сервер. Та, якщо було запущено точку доступу, відключає WiFi-модуль.
     */
    void stop();

    /**
     * @brief Повертає стан прапора, який вказує на те, чи працює зараз файловий сервер.
     *
     * @return true - Якщо сервер працює.
     * @return false - Інакше.
     */
    bool isWorking() const;

    /**
     * @brief Встановлює SSID з яким буде створено точку доступу, якщо відсутнє підключення до маршрутизатора.
     *
     * @param ssid
     */
    void setSSID(const char* ssid);

    /**
     * @brief Встановлює пароль, який буде використано для точки доступу, якщо відсутнє підключення до маршрутизатора.
     *
     * @param pwd
     */
    void setPWD(const char* pwd);

    /**
     * @brief Повертає виділену IP-адресу сервера на маршрутизаторі або IP-адресу сервера на точці доступу.
     *
     * @return String - IP-адреса сервера, якщо сервер працює. Порожній рядок - інакше.
     */
    String getAddress() const;

    /**
     * @brief Повертає значення режиму роботи, яке налаштовано для сервера.
     *
     * @return ServerMode
     */
    ServerMode getServerMode() const;

    /**
     * @brief Встановлює прапор, який визначає чи буде існуючий файл замінений на новий,
     * або ж новий файл буде перейменовано та збережено поряд.
     * Завантаження спочатку записується в тимчасовий файл; старий файл видаляється
     * лише після завершення приймання. У разі помилки перейменування повний тимчасовий
     * файл зберігається, а його шлях записується в лог.
     *
     * @param state Якщо true - файл буде переписано новим вхідним файлом. Якщо false - новий файл буде перейменовано та збережено поряд.
     */
    void setReplaceFile(bool state);

  private:
    /**
     * @brief Запускає задачу файлового сервера.
     *
     * @param params Вказівник на FileServer.
     */
    static void fileServerTask(void* params);
    /**
     * @brief Стежить за з'єднанням під час передавання файлу.
     *
     * @param params Вказівник на FileServer.
     */
    static void clientWatcherTask(void* params);

    /**
     * @brief Налаштовує маршрути та обслуговує запити до зупинки сервера.
     */
    void startWebServer();

    /**
     * @brief Надсилає сторінку завантаження файлів на сервер.
     */
    void handleReceive();
    /**
     * @brief Надсилає список каталогу або запитаний файл.
     */
    void handleSend();
    /**
     * @brief Надсилає єдиний файл, заданий під час запуску сервера.
     */
    void handleSendFile();
    /**
     * @brief Обробляє стан завантаження файлу на сервер.
     */
    void handleFile();
    /**
     * @brief Починає запис завантаження у тимчасовий файл.
     *
     * @param filename Ім'я файлу, передане клієнтом.
     * @return true Якщо тимчасовий файл відкрито; false у разі помилки.
     */
    bool startUpload(const String& filename);
    /**
     * @brief Готує цільовий і тимчасовий шляхи завантаження.
     *
     * @param filename Ім'я файлу, передане клієнтом.
     * @return true Якщо шляхи сформовано; false у разі помилки.
     */
    bool prepareUploadPaths(const String& filename);
    /**
     * @brief Надсилає клієнту повідомлення про помилку завантаження.
     *
     * @param code Код HTTP-відповіді.
     * @param content_type Тип вмісту.
     * @param message Текст відповіді.
     */
    void sendUploadError(int code, const char* content_type, const char* message);
    /**
     * @brief Закриває та видаляє незавершений тимчасовий файл завантаження.
     */
    void discardUpload();
    /**
     * @brief Замінює цільовий файл завершеним тимчасовим завантаженням.
     *
     * @return true Якщо файл переміщено; false якщо завершення не вдалося.
     */
    bool finishUpload();
    /**
     * @brief Надсилає сторінку для незнайденого ресурсу.
     */
    void handle404();

    /**
     * @brief Передає відкритий файл клієнту та закриває його після завершення.
     *
     * @param file Відкритий файл, володіння яким передається методу.
     * @param filename Назва файлу для відповіді.
     * @param file_size Кількість байтів файлу.
     */
    void streamFileToClient(FILE* file, const String& filename, size_t file_size);
    /**
     * @brief Формує шлях у каталозі сервера з перевіреного відносного шляху.
     *
     * @param rel_path Відносний шлях.
     * @param[out] full_path Повний шлях до файлу або каталогу.
     * @return true Якщо шлях сформовано; false якщо пам'яті недостатньо.
     */
    bool buildFullPath(const String& rel_path, String& full_path) const;

  private:
    std::vector<FileInfo> _dir_entries;
    String _server_ip;
    String _server_path;
    String _cached_dir;
    String _ssid;
    String _pwd;
    String _upload_target_path;
    String _upload_temp_path;

    FILE* _in_file{nullptr};
    FileStream* _out_file_stream{nullptr};
    HttpServer* _server{nullptr};
    SemaphoreHandle_t _stream_mutex{nullptr};
    portMUX_TYPE _settings_lock = portMUX_INITIALIZER_UNLOCKED;

    unsigned long _last_delay_ts{0u};

    ServerMode _server_mode{SERVER_MODE_RECEIVE};
    std::atomic<bool> _must_work{false};
    std::atomic<bool> _is_working{false};
    std::atomic<bool> _need_watch_client{false};
    std::atomic<bool> _is_watcher_working{false};
    bool _need_replace_file{false};
    bool _is_dir_cached{false};
    bool _started_ap{false};
    bool _upload_replace{false};
    bool _upload_response_sent{false};
  };
}  // namespace pixeler
