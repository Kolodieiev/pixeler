#pragma once

#include <Arduino.h>
#include <vector>

namespace pixeler
{
  class Uri
  {
  protected:
    const String _uri;

  public:
    /**
     * @brief Створює маршрут із C-рядка.
     *
     * @param uri URI маршруту.
     */
    Uri(const char* uri) : _uri(uri) {}
    /**
     * @brief Створює маршрут із String.
     *
     * @param uri URI маршруту.
     */
    Uri(const String& uri) : _uri(uri) {}
    /**
     * @brief Створює маршрут із рядка програмної пам'яті Arduino.
     *
     * @param uri URI маршруту.
     */
    Uri(const __FlashStringHelper* uri) : _uri((const char*)uri) {}
    virtual ~Uri() {}

    /**
     * @brief Створює копію URI для обробника маршруту.
     *
     * @return Нова копія URI, якою володіє обробник.
     */
    virtual Uri* clone() const
    {
      return new Uri(_uri);
    }

    /**
     * @brief Ініціалізує аргументи шляху для маршруту.
     *
     * @param[out] pathArgs Аргументи шляху.
     */
    virtual void initPathArgs(__attribute__((unused)) std::vector<String>& pathArgs) {}

    /**
     * @brief Перевіряє відповідність URI запиту маршруту.
     *
     * @param requestUri URI запиту.
     * @param[in,out] pathArgs Аргументи шляху.
     * @return true Якщо маршрут відповідає запиту; false інакше.
     */
    virtual bool canHandle(const String& requestUri, __attribute__((unused)) std::vector<String>& pathArgs)
    {
      return _uri == requestUri;
    }
  };
}  // namespace pixeler
