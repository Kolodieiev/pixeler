#pragma once

#include "./HttpServer.h"

namespace pixeler
{
  class FuncReqHandler : public ReqHandler
  {
  public:
    FuncReqHandler(HttpServer::THandlerFunction fn, HttpServer::THandlerFunction ufn, const Uri& uri, HTTPMethod method)
        : _fn(fn), _ufn(ufn), _uri(uri.clone()), _method(method)
    {
      _uri->initPathArgs(pathArgs);
    }

    ~FuncReqHandler() override
    {
      delete _uri;
    }

    bool canHandle(HTTPMethod requestMethod, const String& requestUri) override
    {
      if (_method != HTTP_ANY && _method != requestMethod)
      {
        return false;
      }

      return _uri->canHandle(requestUri, pathArgs);
    }

    bool canUpload(const String& requestUri) override
    {
      if (!_ufn || !canHandle(HTTP_POST, requestUri))
      {
        return false;
      }

      return true;
    }

    bool canRaw(const String& requestUri) override
    {
      (void)requestUri;
      if (!_ufn || _method == HTTP_GET)
      {
        return false;
      }

      return true;
    }

    bool canHandle(HttpServer& server, HTTPMethod requestMethod, const String& requestUri) override
    {
      if (_method != HTTP_ANY && _method != requestMethod)
      {
        return false;
      }

      return _uri->canHandle(requestUri, pathArgs) && (_filter != NULL ? _filter(server) : true);
    }

    bool canUpload(HttpServer& server, const String& requestUri) override
    {
      if (!_ufn || !canHandle(server, HTTP_POST, requestUri))
      {
        return false;
      }

      return true;
    }

    bool canRaw(HttpServer& server, const String& requestUri) override
    {
      (void)requestUri;
      if (!_ufn || _method == HTTP_GET || (_filter != NULL ? _filter(server) == false : false))
      {
        return false;
      }

      return true;
    }

    bool handle(HttpServer& server, HTTPMethod requestMethod, const String& requestUri) override
    {
      if (!canHandle(server, requestMethod, requestUri))
      {
        return false;
      }

      _fn();
      return true;
    }

    void upload(HttpServer& server, const String& requestUri, HTTPUpload& upload) override
    {
      (void)upload;
      if (canUpload(server, requestUri))
      {
        _ufn();
      }
    }

    void raw(HttpServer& server, const String& requestUri, HTTPRaw& raw) override
    {
      (void)raw;
      if (canRaw(server, requestUri))
      {
        _ufn();
      }
    }

    FuncReqHandler& setFilter(HttpServer::FilterFunction filter) override
    {
      _filter = filter;
      return *this;
    }

  protected:
    HttpServer::THandlerFunction _fn;
    HttpServer::THandlerFunction _ufn;
    // _filter should return 'true' when the request should be handled
    // and 'false' when the request should be ignored
    HttpServer::FilterFunction _filter;
    Uri* _uri;
    HTTPMethod _method;
  };
}  // namespace pixeler
