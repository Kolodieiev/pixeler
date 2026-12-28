#pragma once

#include <stdint.h>

#include <vector>

#include "manager/file/FileInfo.h"

namespace pixeler
{
  class FileExplorer
  {
  public:
    enum Result : uint8_t
    {
      OK,
      NOT_MOUNTED,
      INVALID_PATH,
      NOT_FOUND,
      READ_ERROR,
      AT_ROOT
    };

    /**
     * @brief Встановлює корінь навігації та відкриває його.
     *
     * @param path Абсолютний шлях без точки монтування.
     * @return Результат відкриття каталогу.
     */
    Result setRoot(const String& path);

    /**
     * @brief Встановлює розширення файлів для наступної індексації.
     *
     * @param extensions Розширення з крапкою; порожній список дозволяє всі файли.
     * @param case_insensitive Ігнорувати регістр розширень.
     */
    void setExtensions(const std::vector<String>& extensions, bool case_insensitive = true);

    /**
     * @brief Встановлює видимість прихованих елементів для наступної індексації.
     *
     * @param show_hidden true для показу прихованих елементів; false для приховування (типово).
     */
    void setShowHidden(bool show_hidden);

    /**
     * @brief Перевіряє налаштування видимості прихованих елементів.
     *
     * @return true, якщо показ увімкнено; false, якщо вимкнено.
     */
    bool isShowingHidden() const;

    /**
     * @brief Відкриває каталог у межах кореня.
     *
     * @param path Абсолютний шлях без точки монтування.
     * @return Результат відкриття каталогу.
     */
    Result open(const String& path);

    /**
     * @brief Відкриває безпосередній підкаталог.
     *
     * @param name Назва підкаталогу.
     * @return Результат відкриття каталогу.
     */
    Result openChild(const String& name);

    /**
     * @brief Відкриває батьківський каталог у межах кореня.
     *
     * @return Результат переходу або AT_ROOT на межі навігації.
     */
    Result openParent();

    /**
     * @brief Оновлює список поточного каталогу.
     *
     * @return Результат читання каталогу.
     */
    Result refresh();

    /**
     * @brief Повертає шлях поточного каталогу.
     *
     * @return Посилання на шлях.
     */
    const String& getPath() const;

    /**
     * @brief Повертає список поточного каталогу з урахуванням фільтрів останньої індексації.
     *
     * @return Посилання, дійсне до наступної зміни списку.
     */
    const std::vector<FileInfo>& getEntries() const;

    /**
     * @brief Формує шлях безпосереднього елемента поточного каталогу.
     *
     * @param name Назва елемента.
     * @return Шлях або порожній рядок для некоректної назви.
     */
    String getEntryPath(const String& name) const;

    /**
     * @brief Створює каталог у поточному каталозі.
     *
     * @param name Назва нового каталогу.
     * @return true Якщо каталог створено; false у разі помилки.
     */
    bool createDir(const String& name);

    /**
     * @brief Перейменовує елемент поточного каталогу без перезапису.
     *
     * @param old_name Поточна назва.
     * @param new_name Нова назва.
     * @return true Якщо елемент перейменовано; false у разі помилки.
     */
    bool rename(const String& old_name, const String& new_name);

    /**
     * @brief Видаляє файл у поточному каталозі.
     *
     * @param name Назва файлу.
     * @return true Якщо файл видалено; false у разі помилки.
     */
    bool removeFile(const String& name);

    /**
     * @brief Запускає асинхронне видалення елемента.
     *
     * @param name Назва елемента.
     * @return true Якщо задачу запущено; false у разі помилки.
     */
    bool startRemoving(const String& name);

    /**
     * @brief Запускає асинхронне затирання файлу нулями з подальшим видаленням.
     *
     * @param name Назва файлу.
     * @return true Якщо задачу запущено; false у разі помилки.
     */
    bool startWiping(const String& name);

    /**
     * @brief Запускає асинхронне копіювання файлу в поточний каталог.
     *
     * @param source Абсолютний шлях вихідного файлу.
     * @param name Назва нового файлу.
     * @return true Якщо задачу запущено; false у разі помилки.
     */
    bool startCopyingFile(const String& source, const String& name);

    /**
     * @brief Переміщує елемент у поточний каталог без перезапису.
     *
     * @param source Абсолютний шлях вихідного елемента.
     * @param name Назва елемента в цільовому каталозі.
     * @return true Якщо елемент переміщено; false у разі помилки.
     */
    bool move(const String& source, const String& name);

  private:
    Result readDirectory(const String& path, std::vector<FileInfo>& entries) const;
    bool normalize(const String& path, String& result) const;
    bool contains(const String& path) const;

    String _root{"/"};
    String _path{"/"};
    std::vector<String> _extensions;
    std::vector<FileInfo> _entries;
    bool _show_hidden{false};
    bool _case_insensitive{false};
  };
}  // namespace pixeler
