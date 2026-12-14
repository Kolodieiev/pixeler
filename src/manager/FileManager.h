/**
 * @file FileManager.h
 * @brief Абстракція для взаємодії з картою пам'яті
 * @details Не потребує додаткової реалізації.
 * Доступ до методів можна отримати через глобальний об'єкт "_fs".
 */

#pragma once

#include <dirent.h>
#include <sys/stat.h>

#include <atomic>

#include "defines.h"
#include "manager/file/FileInfo.h"
#include "sd_config.h"
#ifdef SD_TYPE_MMC
#include <sd_protocol_types.h>
#endif  // #ifdef SD_TYPE_MMC

namespace pixeler
{
  class FileManager
  {
  public:
    using TaskDoneHandler = std::function<void(bool result, void* arg)>;
    using CopyProgressHandler = std::function<void(uint8_t progress, void* arg)>;

    /**
     * @brief Формує повний шлях до path, з урахуванням точки монтування.
     *
     * @param path Шлях, вказаний без точки монтування
     * @return String
     */
    String makeFullPath(const char* path);

    /**
     * @brief Перевіряє чи існує двійковий файл на карті пам'яті.
     * Виводить повідомлення в журнал, якщо файл відсутній.
     *
     * @param path Шлях до файлу, вказаний без точки монтування
     * @return true - якщо файл існує.
     * @return false - якщо файл не існує або за вказаним шляхом знаходиться директорія
     */
    bool fileExist(const char* path);

    /**
     * @brief Перевіряє чи існує двійковий файл на карті пам'яті.
     * Не виводить повідомлення в журнал, якщо файл відсутній.
     *
     * @param path
     * @return true - якщо файл існує.
     * @return false - якщо файл не існує або за вказаним шляхом знаходиться директорія
     */
    bool fileExistSilently(const char* path);

    /**
     * @brief Перевіряє чи існує папка на карті пам'яті.
     * Виводить повідомлення в журнал, якщо папака не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо папка існує.
     * @return false - якщо папка не існує або за вказаним шляхом знаходиться двійковий файл
     */
    bool dirExist(const char* path);

    /**
     * @brief Перевіряє чи існує папка на карті пам'яті.
     * Не виводить повідомлення в журнал, якщо папака не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо папка існує.
     * @return false - якщо папка не існує або за вказаним шляхом знаходиться двійковий файл
     */
    bool dirExistSilently(const char* path);

    /**
     * @brief Перевіряє чи існує ВказівникНаФайл на карті пам'яті за вказаним шляхом.
     * Виводить повідомлення в журнал, якщо ВказівникНаФайл не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо ВказівникНаФайл існує.
     * @return false - якщо ВказівникНаФайл не існує
     */
    bool exists(const char* path);

    /**
     * @brief Перевіряє чи існує ВказівникНаФайл на карті пам'яті за вказаним шляхом.
     * Не виводить повідомлення в журнал, якщо ВказівникНаФайл не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо ВказівникНаФайл існує.
     * @return false - якщо ВказівникНаФайл не існує
     */
    bool existsSilently(const char* path);

    /**
     * @brief Повертає розмір двійкового файлу за вказаним шляхом.
     *
     * @param path Шлях, вказаний без точки монтування
     * @return size_t - Розмір двійкового файлу в байтах. 0 - Якщо двійковий файл не існує
     */
    size_t getFileSize(const char* path);

    /**
     * @brief Читає метадані ВказівникаНаФайл, що знаходиться за вказаним шляхом.
     *
     * @param out_stat Адреса об'єкта, в який будуть записані метадані про ВказівникНаФайл, якщо він існує.
     * @param path  Шлях до ВказівникаНаФайл, вказаний без точки монтування
     * @return true - Якщо ВказівникНаФайл існує за вказаним шляхом та метадані було прочитано.
     * @return false - Якщо ВказівникНаФайл не існує або не вдалося прочитати його метадані
     */
    bool readStat(struct stat& out_stat, const char* path);

    /**
     * @brief Індексує тільки бінарні файли з указаним розширенням у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param file_ext Розширення бінарних файлів, які повинні бути проіндексовані
     * @param[out] out_entries Адреса вектора результатів, не nullptr; очищується перед індексацією та у разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexFilesByExt(const char* dir_path, const std::vector<String>& file_ext, std::vector<FileInfo>* out_entries);

    /**
     * @brief Індексує усі бінарні файли у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path  Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Адреса вектора результатів, не nullptr; очищується перед індексацією та у разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexFiles(const char* dir_path, std::vector<FileInfo>* out_entries);

    /**
     * @brief Індексує усі папки у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Адреса вектора результатів, не nullptr; очищується перед індексацією та у разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexDirs(const char* dir_path, std::vector<FileInfo>* out_entries);

    /**
     * @brief Індексує усі папки та бінарні файли у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Адреса вектора результатів, не nullptr; очищується перед індексацією та у разі помилки.
     * @return true Якщо каталог успішно прочитано, навіть якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexAll(const char* dir_path, std::vector<FileInfo>* out_entries);

    /**
     * @brief Намагається створити та запустити задачу FreeRTOS, в процесі роботи якої, буде виконана спроба
     * видалити бінарний файл або папку за вказаним шляхом.
     *
     * @param path Шлях до ВказівникаНаФайл, вказаний без точки монтування
     * @return true - якщо задачу було успішно створено та запущено.
     * @return false - якщо вже працює будь-яка інша задача файлового менеджера або не вдалося створити нову задачу за будь-якої причини
     */
    bool startRemoving(const char* path);

    /**
     * @brief Намагається створити та запустити задачу FreeRTOS, в процесі роботи якої буде виконана спроба створити копію вказаного бінарного файлу.
     *
     * @param from Шлях до вказівника на бінарний файл, вказаний без точки монтування, з якого буде виконана спроба створити копію
     * @param to Шлях до бінарного файлу, вказаний без точки монтування, куди буде виконана спроба створити копію
     * @return true - якщо задачу було успішно створено та запущено.
     * @return false - якщо вже працює будь-яка інша задача файлового менеджера або не вдалося створити нову задачу за будь-якої причини
     */
    bool startCopyingFile(const char* from, const char* to);

    /**
     * @brief Відміняє будь-яку запущену поточну задачу файлового менеджера.
     *
     */
    void cancel();

    /**
     * @brief Перейменовує ВказівникНаФайл.
     *
     * @param old_name Старий шлях до ВказівникНаФайл, вказаний без точки монтування
     * @param new_name Новий шлях до ВказівникНаФайл, вказаний без точки монтування
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool rename(const char* old_name, const char* new_name);

    /**
     * @brief Створює папку з указаним іменем.
     *
     * @param path Шлях до папки, вказаний без точки монтування
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool createDir(const char* path);

    /**
     * @brief Видаляє бінарний файл в контексті поточної задачі.
     *
     * @param path Шлях до файлу, вказаний без точки монтування
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool rmFile(const char* path);

    /**
     * @brief Видаляє папку в контексті поточної задачі.
     *
     * @param path Шлях до папки, вказаний без точки монтування
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool rmDir(const char* path);

    /**
     * @brief Читає бінарний файл за вказаним шляхом.
     *
     * @param path Шлях до бінарного файлу, вказаний без точки монтування
     * @param out_buffer Вихідний буфер, куди будуть записані прочитані байти
     * @param len Кількість байтів, які повинні бути прочитані
     * @param seek_pos Позиція від початку бінарного файлу у байтах, з якої необхідно розпочати читання
     * @return size_t - кількість успішно прочитаних байтів.
     * @return 0 - Якщо операція завершилася невдачею за будь-якої причини
     */
    size_t readFile(const char* path, void* out_buffer, size_t len = 1, int32_t seek_pos = 0);

    /**
     * @brief Читає вказану кількість байтів з відкритого бінарного файлу.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @param out_buffer Вихідний буфер, куди будуть записані прочитані байти
     * @param len Кількість байтів, які повинні бути прочитані
     * @param seek_pos Позиція від початку бінарного файлу у байтах, з якої необхідно розпочати читання.
     * Якщо 0 - читає з поточної
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool readFromFileExact(FILE* file, void* out_buffer, size_t len = 1, size_t seek_pos = 0);

    /**
     * @brief Читає вказану кількість байтів з відкритого бінарного файлу.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @param out_buffer Вихідний буфер, куди будуть записані прочитані байти
     * @param len Кількість байтів, які повинні бути прочитані
     * @param seek_pos Позиція від початку бінарного файлу у байтах, з якої необхідно розпочати читання
     * @return size_t - Кількість успішно прочитаних байтів
     */
    size_t readFromFile(FILE* file, void* out_buffer, size_t len = 1, size_t seek_pos = 0);

    /**
     * @brief Читає вміст файлу до рядка.
     *
     * @param path Шлях до бінарного файлу, вказаний без точки монтування
     * @return String - Вміст файлу, якщо читання відбулось успішно.
     * @return Порожній рядок - інакше
     *
     */
    String readFileToStr(const String& path);

    /**
     * @brief Створює або перезаписує бінарний файл, та записує до нього вказану кількість байтів із буфера.
     * Байти записуються блоками, якщо це можливо, для більш швидкого виконання операції.
     * Якщо len == 0, не створює та не змінює файл.
     *
     * @param path Шлях до бінарного файлу, вказаний без точки монтування
     * @param buffer Буфер, з якого байти будуть записані до бінарного файлу
     * @param len Кількість байтів, які повинні бути записані до файлу
     * @return size_t - кількість успішно записаних байтів.
     * @return 0 - якщо операція завершилася невдачею
     */
    size_t writeFile(const char* path, const void* buffer, size_t len);

    /**
     * @brief Перезаписує файл непорожнім буфером і перевіряє повноту запису.
     *
     * @param path Шлях до файлу без точки монтування.
     * @param buffer Буфер із даними.
     * @param len Кількість байтів для запису.
     * @return true, якщо записано всі байти й файл успішно синхронізовано та закрито.
     * false для нульової довжини, неповного запису або помилки.
     */
    bool writeFileExact(const char* path, const void* buffer, size_t len);

    /**
     * @brief Записує вказану кількість байтів до відкритого бінарного файлу.
     * Байти записуються блоками, якщо це можливо, для більш швидкого виконання операції.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @param buffer Буфер, з якого байти будуть записані до бінарного файлу
     * @param len Кількість байтів, які повинні бути записані до файлу
     * @return size_t - кількість успішно записаних байтів.
     * @return 0 - якщо операція завершилася невдачею
     */
    size_t writeToFile(FILE* file, const void* buffer, size_t len);

    /**
     * @brief Повертає вказівник на бінарний файл, який було відкрито у вказаному режимі.
     *
     * @param path Шлях до бінарного файлу, вказаний без точки монтування
     * @param mode Режим відкриття бінарного файлу
     * @return FILE* - вказівник на відкритий бінарний файл.
     * @return NULL - якщо операція завершилася невдачею
     */
    FILE* openFile(const char* path, const char* mode);

    /**
     * @brief Скидає буфер, синхронізує файл із носієм і закриває його навіть у разі помилки.
     *
     * @param[in,out] file Вказівник на відкритий файл. Після виклику дорівнює nullptr.
     * @return true, якщо всі операції успішні, false для nullptr або за помилки будь-якої операції.
     */
    bool closeFile(FILE*& file);

    /**
     * @brief Переміщує каретку у відкритому бінарному файлі.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @param pos Позиція у бінарному файлі, куди повинна бути переміщена каретка
     * @param mode Режим у якому буде переміщена каретка. SEEK_SET; SEEK_CUR; SEEK_END
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool seekPos(FILE* file, int32_t pos, uint8_t mode = SEEK_SET);

    /**
     * @brief Повертає поточну позицію каретки у відкритому бінарному файлі.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @return size_t - позиція каретки.
     * @return 0 - якщо операція завершилася невдачею або каретка ще не була переміщена
     */
    size_t getPos(FILE* file);

    /**
     * @brief Повертає кількість байтів, які лишилися до кінця бінарного файлу від поточної позиції каретки.
     *
     * @param file Вказівник на відкритий бінарний файл
     * @param file_size Розмір файлу у байтах
     * @return size_t - кількість байтів, які лишилися до кінця бінарного файлу від поточної позиції каретки.
     * @return 0 -  якщо операція завершилася невдачею
     */
    size_t available(FILE* file, size_t file_size);

    /**
     * @brief Повертає прогрес операції копіювання бінарного файлу.
     *
     * @return uint8_t - прогрес операції копіювання бінарного файлу у відсотках
     */
    uint8_t getCopyProgress() const;

    /**
     * @brief Встановлює обробник події завершення будь-якої задачі.
     *
     * @param handler Обробник події завершення операції
     * @param arg Аргумент, який буде повернуто обробнику
     */
    void onTaskDone(TaskDoneHandler handler, void* arg);

    /**
     * @brief Встановлює обробник події оновлення прогресу копіювання файлу.
     *
     * @param handler Обробник події оновлення прогресу копіювання файлу
     * @param arg Аргумент, який буде повернуто обробнику
     */
    void onCopyProgress(CopyProgressHandler handler, void* arg);

    /**
     * @brief Повертає стан прапора, який вказує на те, чи запущена в даний момент будь-яка із задач файлового менеджера.
     *
     * @return true - якщо будь-яка із задач файлового менеджера запущена на даний момент.
     * @return false - якщо жодна із задач файлового менеджера наразі не запущена
     */
    bool isWorking() const;

    /**
     * @brief Повертає значення прапора, який вказує чи була успішно завершена остання запущена задача.
     *
     * @return true - Якщо задача завершена успішно.
     * @return false - Інакше
     */
    bool lastTaskResult() const;

    /**
     * @brief Генерує унікальне ім'я файлу на основі переданого імені, якщо вказаний файл вже інсує.
     * Інакше повертає передане ім'я.
     *
     * @param file_path Ім'я файлу, для якого необхідно створити унікальне для каталогу ім'я
     * @return String
     */
    String makeUniqueFilename(const String& file_path);

    /**
     * @brief  Монтує карту пам'яті до, вказаної в налаштуваннях Pixeler, шини SPI.
     *
     * @param bus_mutex Мютекс шини SPI, якщо потрібно
     * @return true - Якщо карту пам'яті було успішно примонтовано зараз або раніше.
     * @return false - Якщо під час монтування виникла помилка
     */
    bool mount(SemaphoreHandle_t bus_mutex = nullptr);

    /**
     * @brief Відмонтовує примонтовану раніше карту пам'яті.
     *
     */
    void unmount();

    /**
     * @brief Перевіряє чи примонтовано будь-яку карту пам'яті в даний момент.
     *
     * @return true - Якщо карта пам'яті примонтована та успішно читається.
     * @return false - Якщо карта не примонтована або недоступна для читання
     */
    bool isMounted() const;

    FileManager();
    FileManager(const FileManager&) = delete;
    FileManager& operator=(const FileManager&) = delete;

    FileManager(FileManager&&) = delete;
    FileManager& operator=(FileManager&&) = delete;

  private:
    enum IndexMode : uint8_t
    {
      INDX_MODE_DIR = 0,
      INDX_MODE_FILES,
      INDX_MODE_FILES_EXT,
      INDX_MODE_ALL
    };

    uint8_t getEntryTypeUnlocked(const char* path, dirent* entry = nullptr);
    //
    bool index(const char* dir_path, IndexMode mode, const std::vector<String>& file_ext, std::vector<FileInfo>* out_entries);
    //
    void rm();
    void copyFile();
    //
    void invokeTaskDone(bool result);
    void invokeCopyProgressUpd(uint8_t progress);

    //
    static void rmTask(void* params);
    static void copyFileTask(void* params);
    //
    size_t writeOptimalUnlocked(int file_desc, const void* buffer, size_t len);
    bool rmFileUnlocked(const char* path, bool make_full = false);
    bool rmDirRecursively(const char* path, bool& was_mutex_taken);
    size_t getFileSizeUnlocked(const char* path);
    size_t availableUnlocked(FILE* file, size_t file_size);
    bool createFileCopy(const String& from, const String& to);
    bool isMountedUnlocked() const;

    void enableSdPower();

  private:
    String _rm_path;
    String _copy_from_path;
    String _copy_to_path;

    TaskDoneHandler _done_handler{nullptr};
    void* _done_arg{nullptr};

    CopyProgressHandler _copy_progress_handler{nullptr};
    void* _copy_progress_arg{nullptr};

    SemaphoreHandle_t _sd_mutex{nullptr};

#ifdef SD_TYPE_MMC
    sdmmc_card_t* _card{nullptr};
#endif  // #ifdef SD_TYPE_MMC

    unsigned long _ts{0};

    std::atomic<uint8_t> _copy_progress{0};

    uint8_t _pdrv{0xFF};

    std::atomic<bool> _is_working{false};
    std::atomic<bool> _is_canceled{false};
    std::atomic<bool> _last_task_result{true};
    bool _is_ext_lock{false};
  };

  /**
   * @brief Глобальний об'єкт для роботи з файловою системою на карті пам'яті.
   *
   */
  extern FileManager _fs;
}  // namespace pixeler
