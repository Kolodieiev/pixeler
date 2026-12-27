/*
  HttpServer.cpp - Dead simple web-server.
  Supports only one simultaneous client, knows how to handle GET and POST.

  Copyright (c) 2014 Ivan Grokhotkov. All rights reserved.

  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public
  License along with this library; if not, write to the Free Software
  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
  Modified 8 May 2015 by Hristo Gochkov (proper post and file upload handling)
*/

#include "./HttpServer.h"

#include <Arduino.h>
#include <esp32-hal-log.h>

#include "./FuncReqHandler.h"
#include "./mimetable.h"
#include "NetworkClient.h"
#include "NetworkServer.h"
#include "esp_random.h"

static const char AUTHORIZATION_HEADER[] = "Authorization";
static const char CONTENT_LENGTH_HEADER[] = "Content-Length";
static const char ETAG_HEADER[] = "If-None-Match";

namespace pixeler
{
  HttpServer::HttpServer(IPAddress addr, int port) : _server(addr, port)
  {
    log_i("HttpServer::HttpServer(addr=%s, port=%d)", addr.toString().c_str(), port);
  }

  HttpServer::HttpServer(int port) : _server(port)
  {
    log_i("HttpServer::HttpServer(port=%d)", port);
  }

  HttpServer::~HttpServer()
  {
    _server.close();

    _clearRequestHeaders();
    _clearResponseHeaders();
    delete[] _currentArgs;
    delete[] _postArgs;

    ReqHandler* handler = _firstHandler;
    while (handler)
    {
      ReqHandler* next = handler->next();
      delete handler;
      handler = next;
    }
    _firstHandler = nullptr;
  }

  void HttpServer::begin()
  {
    close();
    _server.begin();
    _server.setNoDelay(true);
  }

  void HttpServer::begin(uint16_t port)
  {
    close();
    _server.begin(port);
    _server.setNoDelay(true);
  }

  String HttpServer::_extractParam(String& authReq, const String& param, const char delimit)
  {
    const int begin = authReq.indexOf(param);
    if (begin == -1)
      return emptyString;

    return authReq.substring(begin + param.length(), authReq.indexOf(delimit, begin + param.length()));
  }

  String HttpServer::_getRandomHexString()
  {
    char buffer[33];  // buffer to hold 32 Hex Digit + /0
    int i;
    for (i = 0; i < 4; i++)
    {
      sprintf(buffer + (i * 8), "%08lx", static_cast<unsigned long>(esp_random()));
    }
    return String(buffer);
  }

  ReqHandler& HttpServer::on(const Uri& uri, HttpServer::THandlerFunction handler)
  {
    return on(uri, HTTP_ANY, handler);
  }

  ReqHandler& HttpServer::on(const Uri& uri, HTTPMethod method, HttpServer::THandlerFunction fn)
  {
    return on(uri, method, fn, _fileUploadHandler);
  }

  ReqHandler& HttpServer::on(const Uri& uri, HTTPMethod method, HttpServer::THandlerFunction fn, HttpServer::THandlerFunction ufn)
  {
    FuncReqHandler* handler = new FuncReqHandler(fn, ufn, uri, method);
    _addReqHandler(handler);
    return *handler;
  }

  bool HttpServer::removeRoute(const char* uri)
  {
    return removeRoute(String(uri), HTTP_ANY);
  }

  bool HttpServer::removeRoute(const char* uri, HTTPMethod method)
  {
    return removeRoute(String(uri), method);
  }

  bool HttpServer::removeRoute(const String& uri)
  {
    return removeRoute(uri, HTTP_ANY);
  }

  bool HttpServer::removeRoute(const String& uri, HTTPMethod method)
  {
    bool any_handler_removed = false;
    ReqHandler* handler = _firstHandler;
    ReqHandler* previous_handler = nullptr;

    while (handler)
    {
      if (handler->canHandle(method, uri) && _removeReqHandler(handler))
      {
        any_handler_removed = true;
        handler = previous_handler ? previous_handler->next() : _firstHandler;
        continue;
      }
      previous_handler = handler;
      handler = handler->next();
    }

    return any_handler_removed;
  }

  void HttpServer::addHandler(ReqHandler* handler)
  {
    _addReqHandler(handler);
  }

  bool HttpServer::removeHandler(ReqHandler* handler)
  {
    return _removeReqHandler(handler);
  }

  void HttpServer::_addReqHandler(ReqHandler* handler)
  {
    if (!_lastHandler)
    {
      _firstHandler = handler;
      _lastHandler = handler;
    }
    else
    {
      _lastHandler->next(handler);
      _lastHandler = handler;
    }
  }

  bool HttpServer::_removeReqHandler(ReqHandler* handler)
  {
    ReqHandler* current = _firstHandler;
    ReqHandler* previous = nullptr;

    while (current != nullptr)
    {
      if (current == handler)
      {
        if (current == _currentHandler)
        {
          log_e("Cannot remove an active request handler");
          return false;
        }

        if (previous == nullptr)
        {
          _firstHandler = current->next();
        }
        else
        {
          previous->next(current->next());
        }

        if (current == _lastHandler)
        {
          _lastHandler = previous;
        }

        // Delete 'matching' handler
        delete current;
        return true;
      }
      previous = current;
      current = current->next();
    }
    return false;
  }

  void HttpServer::handleClient()
  {
    if (_currentStatus == HC_NONE)
    {
      _currentClient = _server.accept();
      if (!_currentClient)
      {
        if (_nullDelay)
        {
          delay(1);
        }
        return;
      }

      log_v("New client: client.localIP()=%s", _currentClient.localIP().toString().c_str());

      _currentStatus = HC_WAIT_READ;
      _statusChange = millis();
    }

    bool keepCurrentClient = false;
    bool callYield = false;

    if (_currentClient.connected())
    {
      switch (_currentStatus)
      {
        case HC_NONE:
          // No-op to avoid C++ compiler warning
          break;
        case HC_WAIT_READ:
          // Wait for data from client to become available
          if (_currentClient.available())
          {
            _currentClient.setTimeout(HTTP_MAX_SEND_WAIT); /* / 1000 removed, WifiClient setTimeout changed to ms */
            if (_parseRequest(_currentClient))
            {
              _contentLength = CONTENT_LENGTH_NOT_SET;
              _responseCode = 0;
              _clearResponseHeaders();

              _handleRequest();
            }
          }
          else
          {  // !_currentClient.available()
            if (millis() - _statusChange <= HTTP_MAX_DATA_WAIT)
              keepCurrentClient = true;

            callYield = true;
          }
          break;
        case HC_WAIT_CLOSE:
          // Wait for client to close the connection
          if (millis() - _statusChange <= HTTP_MAX_CLOSE_WAIT)
          {
            keepCurrentClient = true;
            callYield = true;
          }
      }
    }

    if (!keepCurrentClient)
    {
      _currentClient = NetworkClient();
      _currentStatus = HC_NONE;
      _currentHandler = nullptr;
      _currentUpload.reset();
      _currentRaw.reset();
    }

    if (callYield)
    {
      yield();
    }
  }

  void HttpServer::close()
  {
    _server.close();
    _currentStatus = HC_NONE;
    abortChunkResponse();
    if (!_headerKeysCount)
    {
      collectHeaders(0, 0);
    }
  }

  void HttpServer::stop()
  {
    close();
  }

  void HttpServer::sendHeader(const String& name, const String& value, bool first)
  {
    if (name.indexOf('\r') != -1 || name.indexOf('\n') != -1)
    {
      log_e("Invalid character in HTTP header name");
      return;
    }

    if (value.indexOf('\r') != -1 || value.indexOf('\n') != -1)
    {
      log_e("Invalid character in HTTP header value");
      return;
    }

    RequestArgument* header = new RequestArgument();
    header->key = name;
    header->value = value;

    if (!_responseHeaders || first)
    {
      header->next = _responseHeaders;
      _responseHeaders = header;
    }
    else
    {
      RequestArgument* last = _responseHeaders;
      while (last->next)
      {
        last = last->next;
      }
      last->next = header;
    }

    _responseHeaderCount++;
  }

  void HttpServer::setContentLength(const size_t contentLength)
  {
    _contentLength = contentLength;
  }

  void HttpServer::enableDelay(bool value)
  {
    _nullDelay = value;
  }

  void HttpServer::enableCORS(bool value)
  {
    _corsEnabled = value;
  }

  void HttpServer::enableCrossOrigin(bool value)
  {
    enableCORS(value);
  }

  void HttpServer::chunkResponseBegin(const char* contentType)
  {
    if (_chunkedResponseActive)
    {
      log_e("Already in chunked response mode");
      return;
    }

    if (contentType && (strchr(contentType, '\r') || strchr(contentType, '\n')))
    {
      log_e("Invalid character in content type");
      return;
    }

    _chunkedResponseActive = true;
    _chunkedClient = _currentClient;

    _contentLength = CONTENT_LENGTH_UNKNOWN;

    String header;
    _prepareHeader(header, 200, contentType, 0);
    if (_currentClientWrite(header.c_str(), header.length()) != header.length())
    {
      log_e("Failed to write chunked response headers");
      abortChunkResponse();
    }
  }

  void HttpServer::chunkWrite(const char* data, size_t length)
  {
    if (!_chunkedResponseActive)
    {
      log_e("Chunked response has not been started");
      return;
    }

    if (length == 0)
      return;

    if (!_chunked)
    {
      if (_chunkedClient.write(reinterpret_cast<const uint8_t*>(data), length) != length)
      {
        log_e("Failed to write response data");
        abortChunkResponse();
      }
      return;
    }

    char chunkSize[11];
    snprintf(chunkSize, sizeof(chunkSize), "%zx\r\n", length);

    if (_chunkedClient.write(chunkSize) != strlen(chunkSize))
    {
      log_e("Failed to write chunk size");
      abortChunkResponse();
      return;
    }

    if (_chunkedClient.write((const uint8_t*)data, length) != length)
    {
      log_e("Failed to write chunk data");
      abortChunkResponse();
      return;
    }

    if (_chunkedClient.write("\r\n") != 2)
    {
      log_e("Failed to write chunk terminator");
      abortChunkResponse();
      return;
    }
  }

  void HttpServer::abortChunkResponse()
  {
    _chunkedResponseActive = false;
    _chunked = false;
    _chunkedClient = NetworkClient();
  }

  void HttpServer::chunkResponseEnd()
  {
    if (!_chunkedResponseActive)
    {
      log_e("Chunked response has not been started");
      return;
    }

    if (_chunked && _chunkedClient.write("0\r\n\r\n", 5) != 5)
    {
      log_e("Failed to write terminating chunk");
    }

    _chunkedClient.clear();
    abortChunkResponse();
    _clearResponseHeaders();
  }

  void HttpServer::_prepareHeader(String& response, int code, const char* content_type, size_t contentLength)
  {
    _responseCode = code;

    response.concat(version());
    response.concat(' ');
    response.concat(String(code));
    response.concat(' ');
    response.concat(responseCodeToString(code));
    response.concat(F("\r\n"));

    using namespace mime;
    if (!content_type)
    {
      content_type = mimeTable[html].mimeType;
    }

    sendHeader(String(F("Content-Type")), String(FPSTR(content_type)), true);
    if (_contentLength == CONTENT_LENGTH_NOT_SET)
    {
      sendHeader(String(FPSTR(CONTENT_LENGTH_HEADER)), String(contentLength));
    }
    else if (_contentLength != CONTENT_LENGTH_UNKNOWN)
    {
      sendHeader(String(FPSTR(CONTENT_LENGTH_HEADER)), String(_contentLength));
    }
    else if (_contentLength == CONTENT_LENGTH_UNKNOWN && _currentVersion)
    {  // HTTP/1.1 or above client
      // let's do chunked
      _chunked = true;
      sendHeader(String(F("Accept-Ranges")), String(F("none")));
      sendHeader(String(F("Transfer-Encoding")), String(F("chunked")));
    }
    if (_corsEnabled)
    {
      sendHeader(String(FPSTR("Access-Control-Allow-Origin")), String("*"));
      sendHeader(String(FPSTR("Access-Control-Allow-Methods")), String("*"));
      sendHeader(String(FPSTR("Access-Control-Allow-Headers")), String("*"));
    }
    sendHeader(String(F("Connection")), String(F("close")));

    for (RequestArgument* header = _responseHeaders; header; header = header->next)
    {
      response.concat(header->key);
      response.concat(F(": "));
      response.concat(header->value);
      response.concat(F("\r\n"));
    }

    response.concat(F("\r\n"));
  }

  void HttpServer::send(int code, const char* content_type, const String& content)
  {
    String header;
    // Can we assume the following?
    // if(code == 200 && content.length() == 0 && _contentLength == CONTENT_LENGTH_NOT_SET)
    //  _contentLength = CONTENT_LENGTH_UNKNOWN;
    _prepareHeader(header, code, content_type, content.length());
    _currentClientWrite(header.c_str(), header.length());
    if (content.length())
    {
      sendContent(content);
    }
  }

  void HttpServer::send(int code, char* content_type, const String& content)
  {
    send(code, (const char*)content_type, content);
  }

  void HttpServer::send(int code, const String& content_type, const String& content)
  {
    send(code, (const char*)content_type.c_str(), content);
  }

  void HttpServer::send(int code, const char* content_type, const char* content)
  {
    const String passStr = (String)content;
    if (strlen(content) != passStr.length())
    {
      log_e("String cast failed.  Use send_P for long arrays");
    }
    send(code, content_type, passStr);
  }

  void HttpServer::send_P(int code, PGM_P content_type, PGM_P content)
  {
    size_t contentLength = 0;

    if (content != NULL)
    {
      contentLength = strlen_P(content);
    }

    String header;
    _prepareHeader(header, code, content_type, contentLength);
    _currentClientWrite(header.c_str(), header.length());
    if (content)
      sendContent_P(content, contentLength);
  }

  void HttpServer::send_P(int code, PGM_P content_type, PGM_P content, size_t contentLength)
  {
    String header;
    _prepareHeader(header, code, content_type, contentLength);
    _currentClientWrite(header.c_str(), header.length());
    if (content)
      sendContent_P(content, contentLength);
  }

  void HttpServer::sendContent(const String& content)
  {
    sendContent(content.c_str(), content.length());
  }

  void HttpServer::sendContent(const char* content, size_t contentLength)
  {
    const char* footer = "\r\n";
    if (_chunked)
    {
      char chunkSize[11];
      snprintf(chunkSize, sizeof(chunkSize), "%zx%s", contentLength, footer);
      _currentClientWrite(chunkSize, strlen(chunkSize));
    }
    _currentClientWrite(content, contentLength);
    if (_chunked)
    {
      _currentClient.write(footer, 2);
      if (contentLength == 0)
      {
        _chunked = false;
      }
    }
  }

  void HttpServer::sendContent_P(PGM_P content)
  {
    sendContent_P(content, strlen_P(content));
  }

  void HttpServer::sendContent_P(PGM_P content, size_t size)
  {
    const char* footer = "\r\n";
    if (_chunked)
    {
      char chunkSize[11];
      snprintf(chunkSize, sizeof(chunkSize), "%zx%s", size, footer);
      _currentClientWrite(chunkSize, strlen(chunkSize));
    }
    _currentClientWrite_P(content, size);
    if (_chunked)
    {
      _currentClient.write(footer, 2);
      if (size == 0)
      {
        _chunked = false;
      }
    }
  }

  void HttpServer::_streamFileCore(const size_t fileSize, const String& fileName, const String& contentType, const int code)
  {
    using namespace mime;
    setContentLength(fileSize);
    if (fileName.endsWith(String(FPSTR(mimeTable[gz].endsWith))) && contentType != String(FPSTR(mimeTable[gz].mimeType)) && contentType != String(FPSTR(mimeTable[none].mimeType)))
    {
      sendHeader(F("Content-Encoding"), F("gzip"));
    }
    send(code, contentType, "");
  }

  String HttpServer::pathArg(unsigned int i) const
  {
    if (_currentHandler != nullptr)
    {
      return _currentHandler->pathArg(i);
    }
    return emptyString;
  }

  String HttpServer::arg(const String& name) const
  {
    for (int j = 0; j < _postArgsLen; ++j)
    {
      if (_postArgs[j].key == name)
      {
        return _postArgs[j].value;
      }
    }
    for (int i = 0; i < _currentArgCount; ++i)
    {
      if (_currentArgs[i].key == name)
      {
        return _currentArgs[i].value;
      }
    }
    return emptyString;
  }

  String HttpServer::arg(int i) const
  {
    if (i >= 0 && i < _currentArgCount)
    {
      return _currentArgs[i].value;
    }
    return emptyString;
  }

  String HttpServer::argName(int i) const
  {
    if (i >= 0 && i < _currentArgCount)
    {
      return _currentArgs[i].key;
    }
    return emptyString;
  }

  int HttpServer::args() const
  {
    return _currentArgCount;
  }

  bool HttpServer::hasArg(const String& name) const
  {
    for (int j = 0; j < _postArgsLen; ++j)
    {
      if (_postArgs[j].key == name)
      {
        return true;
      }
    }
    for (int i = 0; i < _currentArgCount; ++i)
    {
      if (_currentArgs[i].key == name)
      {
        return true;
      }
    }
    return false;
  }

  String HttpServer::header(const String& name) const
  {
    for (RequestArgument* current = _currentHeaders; current; current = current->next)
    {
      if (current->key.equalsIgnoreCase(name))
      {
        return current->value;
      }
    }
    return emptyString;
  }

  void HttpServer::collectHeaders(const char* headerKeys[], const size_t headerKeysCount)
  {
    collectAllHeaders();
    _collectAllHeaders = false;

    _headerKeysCount += headerKeysCount;

    RequestArgument* last = _currentHeaders->next;

    for (int i = 2; i < _headerKeysCount; i++)
    {
      last->next = new RequestArgument();
      last->next->key = headerKeys[i - 2];
      last = last->next;
    }
  }

  String HttpServer::header(int i) const
  {
    if (i < 0)
      return emptyString;

    RequestArgument* current = _currentHeaders;
    while (current && i--)
    {
      current = current->next;
    }
    return current ? current->value : emptyString;
  }

  String HttpServer::headerName(int i) const
  {
    if (i < 0)
      return emptyString;

    RequestArgument* current = _currentHeaders;
    while (current && i--)
    {
      current = current->next;
    }
    return current ? current->key : emptyString;
  }

  int HttpServer::headers() const
  {
    return _headerKeysCount;
  }

  bool HttpServer::hasHeader(const String& name) const
  {
    return header(name).length() > 0;
  }

  String HttpServer::hostHeader() const
  {
    return _hostHeader;
  }

  void HttpServer::onFileUpload(THandlerFunction fn)
  {
    _fileUploadHandler = fn;
  }

  void HttpServer::onNotFound(THandlerFunction fn)
  {
    _notFoundHandler = fn;
  }

  bool HttpServer::_handleRequest()
  {
    bool handled = false;
    if (_currentHandler)
    {
      handled = _currentHandler->process(*this, _currentMethod, _currentUri);
      if (!handled)
      {
        log_e("request handler failed to handle request");
      }
    }
    // DO NOT LOG if _currentHandler == null !!
    // This is is valid use case to handle any other requests
    // Also, this is just causing log flooding
    if (!handled && _notFoundHandler)
    {
      _notFoundHandler();
      handled = true;
    }
    if (!handled)
    {
      using namespace mime;
      send(404, String(FPSTR(mimeTable[html].mimeType)), String(F("Not found: ")) + _currentUri);
      handled = true;
    }
    if (handled)
    {
      _finalizeResponse();
    }
    _currentUri = "";
    return handled;
  }

  void HttpServer::_finalizeResponse()
  {
    if (_chunkedResponseActive)
    {
      chunkResponseEnd();
    }
    else if (_chunked)
    {
      sendContent("");
    }
  }

  String HttpServer::responseCodeToString(int code)
  {
    switch (code)
    {
      case 100:
        return F("Continue");
      case 101:
        return F("Switching Protocols");
      case 200:
        return F("OK");
      case 201:
        return F("Created");
      case 202:
        return F("Accepted");
      case 203:
        return F("Non-Authoritative Information");
      case 204:
        return F("No Content");
      case 205:
        return F("Reset Content");
      case 206:
        return F("Partial Content");
      case 300:
        return F("Multiple Choices");
      case 301:
        return F("Moved Permanently");
      case 302:
        return F("Found");
      case 303:
        return F("See Other");
      case 304:
        return F("Not Modified");
      case 305:
        return F("Use Proxy");
      case 307:
        return F("Temporary Redirect");
      case 400:
        return F("Bad Request");
      case 401:
        return F("Unauthorized");
      case 402:
        return F("Payment Required");
      case 403:
        return F("Forbidden");
      case 404:
        return F("Not Found");
      case 405:
        return F("Method Not Allowed");
      case 406:
        return F("Not Acceptable");
      case 407:
        return F("Proxy Authentication Required");
      case 408:
        return F("Request Time-out");
      case 409:
        return F("Conflict");
      case 410:
        return F("Gone");
      case 411:
        return F("Length Required");
      case 412:
        return F("Precondition Failed");
      case 413:
        return F("Request Entity Too Large");
      case 414:
        return F("Request-URI Too Large");
      case 415:
        return F("Unsupported Media Type");
      case 416:
        return F("Requested range not satisfiable");
      case 417:
        return F("Expectation Failed");
      case 500:
        return F("Internal Server Error");
      case 501:
        return F("Not Implemented");
      case 502:
        return F("Bad Gateway");
      case 503:
        return F("Service Unavailable");
      case 504:
        return F("Gateway Time-out");
      case 505:
        return F("HTTP Version not supported");
      default:
        return F("");
    }
  }

  void HttpServer::_clearResponseHeaders()
  {
    _responseHeaderCount = 0;
    RequestArgument* current = _responseHeaders;
    while (current)
    {
      RequestArgument* next = current->next;
      delete current;
      current = next;
    }
    _responseHeaders = nullptr;
  }

  void HttpServer::_clearRequestHeaders()
  {
    _headerKeysCount = 0;
    RequestArgument* current = _currentHeaders;
    while (current)
    {
      RequestArgument* next = current->next;
      delete current;
      current = next;
    }
    _currentHeaders = nullptr;
  }

  void HttpServer::collectAllHeaders()
  {
    _clearRequestHeaders();

    _currentHeaders = new RequestArgument();
    _currentHeaders->key = FPSTR(AUTHORIZATION_HEADER);

    _currentHeaders->next = new RequestArgument();
    _currentHeaders->next->key = FPSTR(ETAG_HEADER);

    _headerKeysCount = 2;
    _collectAllHeaders = true;
  }

  const String& HttpServer::responseHeader(String name) const
  {
    for (RequestArgument* current = _responseHeaders; current; current = current->next)
    {
      if (current->key.equalsIgnoreCase(name))
      {
        return current->value;
      }
    }
    return emptyString;
  }

  const String& HttpServer::responseHeader(int i) const
  {
    if (i < 0)
      return emptyString;

    RequestArgument* current = _responseHeaders;
    while (current && i--)
    {
      current = current->next;
    }
    return current ? current->value : emptyString;
  }

  const String& HttpServer::responseHeaderName(int i) const
  {
    if (i < 0)
      return emptyString;

    RequestArgument* current = _responseHeaders;
    while (current && i--)
    {
      current = current->next;
    }
    return current ? current->key : emptyString;
  }

  bool HttpServer::hasResponseHeader(const String& name) const
  {
    for (RequestArgument* current = _responseHeaders; current; current = current->next)
      if (current->key.equalsIgnoreCase(name))
        return true;

    return false;
  }

  int HttpServer::clientContentLength() const
  {
    return _clientContentLength;
  }

  const String HttpServer::version() const
  {
    String v;
    v.reserve(8);
    v.concat(F("HTTP/1."));
    v.concat(_currentVersion);
    return v;
  }

  int HttpServer::responseCode() const
  {
    return _responseCode;
  }

  int HttpServer::responseHeaders() const
  {
    return _responseHeaderCount;
  }
}  // namespace pixeler
