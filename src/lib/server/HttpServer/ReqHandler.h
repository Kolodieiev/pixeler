#pragma once

#include <WString.h>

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

    virtual bool canHandle(HTTPMethod method, const String& uri)
    {
      (void)method;
      (void)uri;
      return false;
    }
    virtual bool canUpload(const String& uri)
    {
      (void)uri;
      return false;
    }
    virtual bool canRaw(const String& uri)
    {
      (void)uri;
      return false;
    }

    /*
      note: new handler API with support for filters etc.
    */

    virtual bool canHandle(HttpServer& server, HTTPMethod method, const String& uri)
    {
      (void)server;
      (void)method;
      (void)uri;
      return false;
    }
    virtual bool canUpload(HttpServer& server, const String& uri)
    {
      (void)server;
      (void)uri;
      return false;
    }
    virtual bool canRaw(HttpServer& server, const String& uri)
    {
      (void)server;
      (void)uri;
      return false;
    }
    virtual bool handle(HttpServer& server, HTTPMethod requestMethod, const String& requestUri)
    {
      (void)server;
      (void)requestMethod;
      (void)requestUri;
      return false;
    }
    virtual void upload(HttpServer& server, const String& requestUri, HTTPUpload& upload)
    {
      (void)server;
      (void)requestUri;
      (void)upload;
    }
    virtual void raw(HttpServer& server, const String& requestUri, HTTPRaw& raw)
    {
      (void)server;
      (void)requestUri;
      (void)raw;
    }

    virtual ReqHandler& setFilter(std::function<bool(HttpServer&)> filter)
    {
      (void)filter;
      return *this;
    }

    ReqHandler* next()
    {
      return _next;
    }
    void next(ReqHandler* r)
    {
      _next = r;
    }

    bool process(HttpServer& server, HTTPMethod requestMethod, String requestUri);

  private:
    ReqHandler* _next = nullptr;

  protected:
    std::vector<String> pathArgs;

  public:
    const String& pathArg(unsigned int i)
    {
      assert(i < pathArgs.size());
      return pathArgs[i];
    }
  };
}  // namespace pixeler
