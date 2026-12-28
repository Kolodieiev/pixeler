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
#include <functional>
#include <vector>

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
    static constexpr char SD_MOUNTPOINT[] = "/sd";
    static constexpr char USB_MOUNTPOINT[] = "/usb";

    struct RawBlockAccess
    {
      uint32_t sector_count{0};
      uint32_t sector_size{0};
    };

    using TaskDoneHandler = std::function<void(bool result, void* arg)>;
    using CopyProgressHandler = std::function<void(uint8_t progress, void* arg)>;

    /**
     * @brief Перевіряє, чи вказує шлях на примонтований USB-накопичувач.
     *
     * @param path Шлях до файлу або каталогу.
     * @return true, якщо шлях дорівнює "/usb" або починається з "/usb/", інакше false.
     */
    static bool isUsbPath(const char* path);

    /**
     * @brief Формує повний шлях до path, з урахуванням точки монтування.
     *
     * @param path Шлях, вказаний без точки монтування
     * @return Повний шлях або порожній рядок у разі помилки.
     */
    String makeFullPath(const char* path);

    /**
     * @brief Перевіряє, чи існує файл на карті пам'яті.
     * Виводить повідомлення в журнал, якщо файл відсутній.
     *
     * @param path Шлях до файлу, вказаний без точки монтування
     * @return true - якщо файл існує.
     * @return false - якщо файл не існує або за вказаним шляхом знаходиться директорія
     */
    bool fileExist(const char* path);

    /**
     * @brief Перевіряє, чи існує файл на карті пам'яті.
     * Не виводить повідомлення в журнал, якщо файл відсутній.
     *
     * @param path Шлях до файлу без точки монтування.
     * @return true - якщо файл існує.
     * @return false - якщо файл не існує або за вказаним шляхом знаходиться директорія
     */
    bool fileExistSilently(const char* path);

    /**
     * @brief Перевіряє, чи існує папка на карті пам'яті.
     * Виводить повідомлення в журнал, якщо папка не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо папка існує.
     * @return false - якщо папка не існує або за вказаним шляхом знаходиться двійковий файл
     */
    bool dirExist(const char* path);

    /**
     * @brief Перевіряє, чи існує папка на карті пам'яті.
     * Не виводить повідомлення в журнал, якщо папка не існує.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true - якщо папка існує.
     * @return false - якщо папка не існує або за вказаним шляхом знаходиться двійковий файл
     */
    bool dirExistSilently(const char* path);

    /**
     * @brief Перевіряє наявність файлу або каталогу й журналює невдачу.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true, якщо файл або каталог знайдено, інакше false.
     */
    bool exists(const char* path);

    /**
     * @brief Перевіряє наявність файлу або каталогу без запису в журнал.
     *
     * @param path Шлях, вказаний без точки монтування.
     * @return true, якщо файл або каталог знайдено, інакше false.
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
     * @brief Читає метадані файлу або каталогу.
     *
     * @param[out] out_stat Метадані, дійсні в разі успіху.
     * @param path Шлях без точки монтування.
     * @return true, якщо метадані прочитано, інакше false.
     */
    bool readStat(struct stat& out_stat, const char* path);

    /**
     * @brief Індексує тільки бінарні файли з указаним розширенням у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param file_ext Розширення бінарних файлів, які повинні бути проіндексовані
     * @param[out] out_entries Вектор результатів. Очищується перед індексацією та в разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexFilesByExt(const char* dir_path, const std::vector<String>& file_ext, std::vector<FileInfo>& out_entries);

    /**
     * @brief Індексує усі бінарні файли у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path  Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Вектор результатів. Очищується перед індексацією та в разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexFiles(const char* dir_path, std::vector<FileInfo>& out_entries);

    /**
     * @brief Індексує усі папки у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Вектор результатів. Очищується перед індексацією та в разі помилки.
     * @return true Якщо каталог прочитано, зокрема якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexDirs(const char* dir_path, std::vector<FileInfo>& out_entries);

    /**
     * @brief Індексує усі папки та бінарні файли у вказаній папці без обходу вкладених директорій.
     *
     * @param dir_path Шлях до папки, в якій повинна бути виконана індексація, вказаний без точки монтування
     * @param[out] out_entries Вектор результатів. Очищується перед індексацією та в разі помилки.
     * @return true Якщо каталог успішно прочитано, навіть якщо він порожній.
     * @return false Якщо каталог недоступний або сталася помилка читання.
     */
    bool indexAll(const char* dir_path, std::vector<FileInfo>& out_entries);

    /**
     * @brief Запускає фонове видалення файлу або дерева каталогів.
     * Видалення кореня карти й переходи до батьківського каталогу заборонено.
     *
     * @param path Шлях до файлу або каталогу без точки монтування.
     * @return true - якщо задачу було успішно створено та запущено.
     * @return false - якщо вже працює будь-яка інша задача файлового менеджера або не вдалося створити нову задачу за будь-якої причини
     */
    bool startRemoving(const char* path);

    /**
     * @brief Запускає фонове затирання файлу нулями з подальшим видаленням.
     *
     * @param path Шлях до файлу без точки монтування.
     * @return true - якщо задачу було успішно створено та запущено.
     * @return false - якщо вже працює інша задача або шлях не вказує на файл.
     */
    bool startWiping(const char* path);

    /**
     * @brief Запускає фонове копіювання файлу.
     *
     * @param from Шлях до джерела без точки монтування.
     * @param to Бажаний шлях копії без точки монтування.
     * @return true - якщо задачу було успішно створено та запущено.
     * @return false - якщо вже працює будь-яка інша задача файлового менеджера або не вдалося створити нову задачу за будь-якої причини
     */
    bool startCopyingFile(const char* from, const char* to);

    /**
     * @brief Запитує скасування поточної операції копіювання або видалення.
     */
    void cancel();

    /**
     * @brief Перейменовує файл або каталог.
     *
     * @param old_name Поточний шлях без точки монтування.
     * @param new_name Новий шлях без точки монтування.
     * @param replace Дозволити заміну наявного файла зі збереженням резервної копії під час операції.
     * @return true - якщо операція виконана успішно.
     * @return false - якщо операція завершилася невдачею
     */
    bool rename(const char* old_name, const char* new_name, bool replace = false);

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
     * @brief Перезаписує файл нулями на весь його розмір, синхронізує та видаляє в поточній задачі.
     *
     * @param path Шлях до файлу, вказаний без точки монтування.
     * @return true - якщо файл успішно затерто та видалено.
     * @return false - якщо операція завершилася невдачею.
     */
    bool wipeFile(const char* path);

    /**
     * @brief Рекурсивно видаляє каталог разом із вмістом у поточній задачі.
     * Видалення кореня карти й переходи до батьківського каталогу заборонено.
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
     * @param[out] out_buffer Буфер для прочитаних байтів.
     * @param len Кількість байтів, які повинні бути прочитані
     * @param seek_pos Позиція від початку бінарного файлу у байтах, з якої необхідно розпочати читання
     * @return size_t - кількість успішно прочитаних байтів.
     * @return 0 - Якщо операція завершилася невдачею за будь-якої причини
     */
    size_t readFile(const char* path, void* out_buffer, size_t len = 1, int32_t seek_pos = 0);

    /**
     * @brief Читає вказану кількість байтів з відкритого бінарного файлу.
     *
     * @param[in,out] file Відкритий файл, позиція якого змінюється під час читання.
     * @param[out] out_buffer Буфер для прочитаних байтів.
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
     * @param[in,out] file Відкритий файл, позиція якого змінюється під час читання.
     * @param[out] out_buffer Буфер для прочитаних байтів.
     * @param len Кількість байтів, які повинні бути прочитані
     * @param seek_pos Зміщення в байтах від початку файлу або 0 для читання з поточної позиції.
     * @return size_t - Кількість успішно прочитаних байтів
     */
    size_t readFromFile(FILE* file, void* out_buffer, size_t len = 1, size_t seek_pos = 0);

    /**
     * @brief Читає текст до першого нульового байта або кінця файлу.
     *
     * @param path Шлях до бінарного файлу, вказаний без точки монтування
     * @return Прочитаний текст або порожній рядок, якщо даних немає чи читання не вдалося.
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
     * @param[in,out] file Відкритий файл, до якого записуються дані.
     * @param buffer Буфер, з якого байти будуть записані до бінарного файлу
     * @param len Кількість байтів, які повинні бути записані до файлу
     * @return size_t - кількість успішно записаних байтів.
     * @return 0 - якщо операція завершилася невдачею
     */
    size_t writeToFile(FILE* file, const void* buffer, size_t len);

    /**
     * @brief Повертає вказівник на бінарний файл, який було відкрито у вказаному режимі.
     * Закривайте файл через closeFile(), щоб дозволити відмонтування карти.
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
     * @param[in,out] file Відкритий файл, позицію якого потрібно змінити.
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
     * Виклик під час фонової задачі спричиняє її скасування, відмонтування та перезапуск ESP32.
     *
     * @param handler Обробник події завершення операції
     * @param arg Аргумент, який буде повернуто обробнику
     */
    void onTaskDone(TaskDoneHandler handler, void* arg);

    /**
     * @brief Встановлює обробник події оновлення прогресу копіювання файлу.
     * Виклик під час фонової задачі спричиняє її скасування, відмонтування та перезапуск ESP32.
     *
     * @param handler Обробник події оновлення прогресу копіювання файлу
     * @param arg Аргумент, який буде повернуто обробнику
     */
    void onCopyProgress(CopyProgressHandler handler, void* arg);

    /**
     * @brief Перевіряє, чи зайнятий менеджер фоновою операцією.
     *
     * @return true - якщо будь-яка із задач файлового менеджера запущена на даний момент.
     * @return false - якщо жодна із задач файлового менеджера наразі не запущена
     */
    bool isWorking() const;

    /**
     * @brief Повертає результат останньої завершеної фонової операції.
     *
     * @return true - Якщо задача завершена успішно.
     * @return false - Інакше
     */
    bool lastTaskResult() const;

    /**
     * @brief Додає числовий суфікс до імені, якщо файл уже існує.
     * Інакше повертає передане ім'я.
     *
     * @param file_path Ім'я файлу, для якого необхідно створити унікальне для каталогу ім'я
     * @return Вільний шлях або порожній рядок, якщо підібрати ім'я не вдалося.
     */
    String makeUniqueFilename(const String& file_path);

    /**
     * @brief Монтує карту пам'яті через налаштований інтерфейс SPI або SDMMC.
     *
     * @param bus_mutex Спільний м'ютекс шини або nullptr для власного м'ютекса.
     * @return true - Якщо карту пам'яті було успішно примонтовано зараз або раніше.
     * @return false - Якщо під час монтування виникла помилка
     */
    bool mount(SemaphoreHandle_t bus_mutex = nullptr);

    /**
     * @brief Відмонтовує карту, якщо немає активних операцій, задач і відкритих файлів.
     * У разі відмови записує причину в журнал.
     */
    void unmount();

    /**
     * @brief Перевіряє, чи примонтовано сховище за вказаною точкою монтування або шляхом.
     *
     * @param path Точка монтування або шлях (за замовчуванням SD_MOUNTPOINT).
     * @param silent Якщо true, не записує помилку в журнал при відсутності монтування.
     * @return true, якщо сховище примонтоване та доступне для читання; false інакше.
     */
    bool isMounted(const char* path = SD_MOUNTPOINT, bool silent = false) const;

    /**
     * @brief Перевіряє, чи примонтовано зовнішній USB-накопичувач.
     *
     * @return true, якщо USB-накопичувач примонтовано за точкою /usb, інакше false.
     */
    bool isUsbMounted() const;

    /**
     * @brief Оновлює внутрішній прапорець доступності USB-накопичувача.
     * Призначений для виклику з UsbManager.
     *
     * @param mounted true після успішного монтування /usb, false після відмонтування.
     */
    void __setUsbMounted(bool mounted);

    /**
     * @brief Переводить SD-карту в режим прямого блокового доступу для USB-кардрідера.
     * Відмонтовує FATFS, перевіряє відсутність відкритих файлів і фонових задач.
     *
     * @param[out] out_info Кількість та розмір секторів SD-карти у разі успіху.
     * @return true, якщо блоковий доступ захоплено, інакше false.
     */
    bool acquireRawBlockAccess(RawBlockAccess& out_info);

    /**
     * @brief Читає сирі сектори SD-карти в режимі кардрідера.
     *
     * @param lba Номер початкового сектора.
     * @param[out] buffer Буфер для прочитаних даних.
     * @param sector_count Кількість секторів.
     * @return true, якщо читання успішне, інакше false.
     */
    bool readRawSectors(uint32_t lba, uint8_t* buffer, uint32_t sector_count);

    /**
     * @brief Записує сирі сектори SD-карти в режимі кардрідера.
     *
     * @param lba Номер початкового сектора.
     * @param buffer Буфер із даними для запису.
     * @param sector_count Кількість секторів.
     * @return true, якщо запис успішний, інакше false.
     */
    bool writeRawSectors(uint32_t lba, const uint8_t* buffer, uint32_t sector_count);

    /**
     * @brief Перевіряє прапор некоректного відмонтування (dirty bit) на FAT32-розділі в режимі кардрідера.
     *
     * @return true, якщо виявлено встановлений dirty bit на FAT32; false інакше або при помилці читання.
     */
    bool isRawFat32Dirty();

    /**
     * @brief Завершує режим прямого блокового доступу й повторно монтує FATFS на SD-карті.
     */
    void releaseRawBlockAccess();

    /** @brief Створює менеджер без примонтованої карти. */
    FileManager();
    FileManager(const FileManager&) = delete;
    FileManager& operator=(const FileManager&) = delete;

    FileManager(FileManager&&) = delete;
    FileManager& operator=(FileManager&&) = delete;

  private:
    enum class CardState : uint8_t
    {
      UNMOUNTED,
      READY,
      BUSY_USB,
      UNMOUNTING,
      RESTARTING
    };

    enum class Task : uint8_t
    {
      IDLE,
      COPY,
      REMOVE,
      WIPE
    };

    enum IndexMode : uint8_t
    {
      DIRECTORIES,
      FILES,
      FILES_BY_EXTENSION,
      ALL_ENTRIES
    };

    /**
     * @brief Визначає тип запису за метаданими під захопленим м'ютексом.
     *
     * @param path Повний шлях.
     * @return DT_REG, DT_DIR або DT_UNKNOWN, якщо тип не визначено.
     */
    static uint8_t getEntryTypeUnlocked(const char* path);

    /**
     * @brief Збирає та сортує записи одного каталогу.
     *
     * @param dir_path Шлях без точки монтування.
     * @param mode Види записів для відбору.
     * @param file_ext Суфікси для режиму FILES_BY_EXTENSION.
     * @param[out] out_entries Відібрані записи або порожній вектор у разі помилки.
     * @return true після повного обходу, false у разі помилки.
     */
    bool index(const char* dir_path, IndexMode mode, const std::vector<String>& file_ext, std::vector<FileInfo>& out_entries);

    /**
     * @brief Читає з дескриптора під захопленим м'ютексом.
     *
     * @param fd Дескриптор джерела.
     * @param[out] buffer Буфер для прочитаних даних.
     * @param len Максимальна кількість байтів.
     * @param offset Зміщення від початку або 0 для поточної позиції.
     * @return Кількість прочитаних байтів або 0 у разі помилки.
     */
    static size_t readUnlocked(int fd, void* buffer, size_t len, size_t offset);

    /**
     * @brief Записує дані блоками під захопленим м'ютексом.
     *
     * @param fd Дескриптор призначення.
     * @param buffer Дані для запису.
     * @param len Кількість байтів.
     * @return Фактична кількість записаних байтів.
     */
    static size_t writeBlocksUnlocked(int fd, const void* buffer, size_t len);

    /**
     * @brief Синхронізує і закриває дескриптор запису.
     *
     * @param fd Відкритий дескриптор.
     * @param path Шлях для діагностики.
     * @return true, якщо обидві операції успішні, інакше false.
     */
    static bool finishWriteUnlocked(int fd, const char* path);

    /**
     * @brief Синхронізує та закриває потік під захопленим м'ютексом.
     *
     * @param[in,out] file Відкритий потік, недійсний після виклику.
     * @return true, якщо всі операції успішні, інакше false.
     */
    static bool closeStreamUnlocked(FILE* file);

    /**
     * @brief Читає позицію, зберігаючи відмінність між початком файлу й помилкою.
     *
     * @param file Відкритий файл.
     * @return Позиція в байтах або -1 у разі помилки.
     */
    off_t currentPosition(FILE* file) const;

    /**
     * @brief Резервує менеджер і запускає фонову операцію.
     *
     * @param task Операція копіювання або видалення.
     * @param source Шлях до джерела без точки монтування.
     * @param destination Шлях копії або nullptr для видалення.
     * @return true, якщо задачу запущено, false у разі зайнятості або помилки.
     */
    bool startTask(Task task, const char* source, const char* destination);
    bool wipeEntry();
    bool wipeFileUnlocked(const char* path, bool cancellable);

    /**
     * @brief Виконує фонову операцію, повідомляє результат і завершує задачу.
     *
     * @param params Адреса менеджера, що створив задачу.
     */
    static void runTask(void* params);

    /**
     * @brief Звільняє менеджер після завершення задачі або невдалого запуску.
     * Якщо запитано аварійну зупинку, завершує доступ до карти й перезапускає ESP32.
     */
    void finishTask();

    /**
     * @brief Замінює обробник лише у стані спокою, інакше запитує аварійну зупинку.
     *
     * @param[in,out] current Поточний обробник.
     * @param[in,out] current_arg Аргумент поточного обробника.
     * @param[in,out] handler Новий обробник, який обмінюється з поточним.
     * @param arg Новий аргумент.
     */
    template <typename Handler>
    void setHandler(Handler& current, void*& current_arg, Handler& handler, void* arg);

    /**
     * @brief Видаляє файл або дерево каталогів у фоновій задачі.
     *
     * @return true після видалення, false у разі помилки або скасування.
     */
    bool removeEntry();

    /**
     * @brief Видаляє файл під захопленим м'ютексом.
     *
     * @param path Повний шлях.
     * @return true після видалення, false у разі помилки.
     */
    static bool rmFileUnlocked(const char* path);

    /**
     * @brief Видаляє дерево каталогів, повертаючи керування із захопленим м'ютексом.
     *
     * @param path Повний шлях до каталогу.
     * @param[in,out] last_yield_ms Час останньої поступки процесором для всього дерева.
     * @return true після видалення, false у разі помилки або скасування.
     */
    bool rmDirRecursively(const char* path, unsigned long& last_yield_ms);

    /**
     * @brief Підбирає ім'я копії та обробляє результат фонової операції.
     *
     * @return true після копіювання, false у разі помилки або скасування.
     */
    bool copyFile();

    /**
     * @brief Відкриває джерело копії та визначає розмір за його дескриптором.
     *
     * @param path Повний шлях до джерела.
     * @param[out] file_size Розмір джерела в байтах.
     * @return Дескриптор джерела або -1 у разі помилки.
     */
    static int openCopySourceUnlocked(const char* path, size_t& file_size);

    /**
     * @brief Копіює дані та видаляє створену копію в разі скасування.
     *
     * @param from Повний шлях до джерела.
     * @param to Повний шлях до копії.
     * @return true після успішного запису, false у разі помилки або скасування.
     */
    bool createFileCopy(const char* from, const char* to);

    /**
     * @brief Повідомляє про зміну прогресу поза м'ютексом карти.
     *
     * @param progress Відсоток скопійованих даних.
     */
    void notifyCopyProgress(uint8_t progress);

    /**
     * @brief Після захоплення м'ютекса менеджера додатково блокує спільну шину SPI.
     *
     * @return Блокування зовнішньої шини або порожнє значення для власного м'ютекса.
     */
    auto lockBus() const;

    /**
     * @brief Ініціалізує налаштований інтерфейс і монтує файлову систему.
     *
     * @return true після монтування, false у разі помилки.
     */
    bool mountCardUnlocked();

    /** @brief Закриває потоки й відмонтовує карту під захопленим м'ютексом менеджера. */
    void releaseCardUnlocked();

    /** @brief Звільняє ресурси файлової системи та карти під захопленим м'ютексом. */
    void unmountCardUnlocked();

    /**
     * @brief Перевіряє, чи доступний хоча б один примонтований носій (SD або USB).
     *
     * @return true, якщо SD або USB примонтовано, інакше false.
     */
    bool isStorageReadyUnlocked() const;

    /**
     * @brief Перевіряє доступність кореневого каталогу під захопленим м'ютексом.
     *
     * @return true, якщо кореневий каталог доступний, інакше false.
     */
    bool isMountedUnlocked() const;

    /** @brief Виконує цикл живлення карти, якщо налаштовано керування живленням. */
    static void enableSdPower();

  private:
    String _source_path;
    String _copy_to_path;

    TaskDoneHandler _done_handler{nullptr};
    void* _done_arg{nullptr};

    CopyProgressHandler _copy_progress_handler{nullptr};
    void* _copy_progress_arg{nullptr};

    StaticSemaphore_t _mutex_storage;
    const SemaphoreHandle_t _ACCESS_MUTEX;
    SemaphoreHandle_t _sd_mutex;
    std::vector<FILE*> _open_files;
    portMUX_TYPE _state_lock = portMUX_INITIALIZER_UNLOCKED;
    uint32_t _active_removals{0};

#ifdef SD_TYPE_MMC
    sdmmc_card_t* _card{nullptr};
#endif  // #ifdef SD_TYPE_MMC

    std::atomic<uint8_t> _copy_progress{0};
    uint8_t _pdrv;
    std::atomic<CardState> _card_state{CardState::UNMOUNTED};
    std::atomic<Task> _active_task{Task::IDLE};
    std::atomic<bool> _is_canceled{false};
    std::atomic<bool> _last_task_result{true};
    std::atomic<bool> _usb_mounted{false};
  };

  /**
   * @brief Глобальний об'єкт для роботи з файловою системою на карті пам'яті.
   *
   */
  extern FileManager _fs;
}  // namespace pixeler
