#pragma once

#include <WString.h>

#include <cassert>
#include <functional>
#include <vector>

#include "./HTTP_Method.h"
#include "./HttpTypes.h"
#include "./Uri.h"

namespace pixeler
{
  class HttpServer;

  class ReqHandler
  {
  public:
    virtual ~ReqHandler() {}
    /*
      note: old handler API for backward compatibility
    */

    /**
     * @brief Перевіряє відповідність маршруту запиту через сумісний API.
     *
     * @param method Метод запиту.
     * @param uri URI запиту.
     * @return true Якщо маршрут підходить; false інакше.
     */
    virtual bool canHandle(HTTPMethod method, const String& uri)
    {
      (void)method;
      (void)uri;
      return false;
    }
    /**
     * @brief Перевіряє можливість завантаження файлу через сумісний API.
     *
     * @param uri URI запиту.
     * @return true Якщо завантаження підтримується; false інакше.
     */
    virtual bool canUpload(const String& uri)
    {
      (void)uri;
      return false;
    }
    /**
     * @brief Перевіряє можливість приймання raw-даних через сумісний API.
     *
     * @param uri URI запиту.
     * @return true Якщо raw-дані підтримуються; false інакше.
     */
    virtual bool canRaw(const String& uri)
    {
      (void)uri;
      return false;
    }

    /*
      note: new handler API with support for filters etc.
    */

    /**
     * @brief Перевіряє відповідність маршруту запиту.
     *
     * @param server Сервер запиту.
     * @param method Метод запиту.
     * @param uri URI запиту.
     * @return true Якщо маршрут підходить; false інакше.
     */
    virtual bool canHandle(HttpServer& server, HTTPMethod method, const String& uri)
    {
      (void)server;
      (void)method;
      (void)uri;
      return false;
    }
    /**
     * @brief Перевіряє можливість завантаження файлу.
     *
     * @param server Сервер запиту.
     * @param uri URI запиту.
     * @return true Якщо завантаження підтримується; false інакше.
     */
    virtual bool canUpload(HttpServer& server, const String& uri)
    {
      (void)server;
      (void)uri;
      return false;
    }
    /**
     * @brief Перевіряє можливість приймання raw-даних.
     *
     * @param server Сервер запиту.
     * @param uri URI запиту.
     * @return true Якщо raw-дані підтримуються; false інакше.
     */
    virtual bool canRaw(HttpServer& server, const String& uri)
    {
      (void)server;
      (void)uri;
      return false;
    }
    /**
     * @brief Обробляє запит, що відповідає маршруту.
     *
     * @param server Сервер запиту.
     * @param requestMethod Метод запиту.
     * @param requestUri URI запиту.
     * @return true Якщо запит оброблено; false інакше.
     */
    virtual bool handle(HttpServer& server, HTTPMethod requestMethod, const String& requestUri)
    {
      (void)server;
      (void)requestMethod;
      (void)requestUri;
      return false;
    }
    /**
     * @brief Передає обробнику поточний стан завантаження файлу.
     *
     * @param server Сервер запиту.
     * @param requestUri URI запиту.
     * @param[in,out] upload Стан завантаження.
     */
    virtual void upload(HttpServer& server, const String& requestUri, HTTPUpload& upload)
    {
      (void)server;
      (void)requestUri;
      (void)upload;
    }
    /**
     * @brief Передає обробнику поточний стан приймання raw-даних.
     *
     * @param server Сервер запиту.
     * @param requestUri URI запиту.
     * @param[in,out] raw Стан приймання.
     */
    virtual void raw(HttpServer& server, const String& requestUri, HTTPRaw& raw)
    {
      (void)server;
      (void)requestUri;
      (void)raw;
    }

    /**
     * @brief Встановлює фільтр запитів, якщо обробник його підтримує.
     *
     * @param filter Фільтр сервера.
     * @return Посилання на обробник.
     */
    virtual ReqHandler& setFilter(std::function<bool(HttpServer&)> filter)
    {
      (void)filter;
      return *this;
    }

    /**
     * @brief Повертає наступний обробник у списку.
     *
     * @return Наступний обробник або nullptr.
     */
    ReqHandler* next()
    {
      return _next;
    }
    /**
     * @brief Встановлює наступний обробник у списку.
     *
     * @param r Наступний обробник або nullptr.
     */
    void next(ReqHandler* r)
    {
      _next = r;
    }

    /**
     * @brief Передає запит у метод handle().
     *
     * @param server Сервер запиту.
     * @param requestMethod Метод запиту.
     * @param requestUri URI запиту.
     * @return true Якщо запит оброблено; false інакше.
     */
    bool process(HttpServer& server, HTTPMethod requestMethod, String requestUri);

  private:
    ReqHandler* _next = nullptr;

  protected:
    std::vector<String> pathArgs;

  public:
    /**
     * @brief Повертає аргумент шляху за індексом.
     *
     * @param i Індекс наявного аргументу.
     * @return Посилання на аргумент шляху.
     */
    const String& pathArg(unsigned int i)
    {
      assert(i < pathArgs.size());
      return pathArgs[i];
    }
  };
}  // namespace pixeler
