/*
  Parsing.cpp - HTTP request parsing.

  Copyright (c) 2015 Ivan Grokhotkov. All rights reserved.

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

#include <Arduino.h>
#include <esp32-hal-log.h>
#include <limits.h>

#include "./HttpServer.h"
#include "./mimetable.h"
#include "NetworkClient.h"
#include "NetworkServer.h"

#ifndef FServer_MAX_POST_ARGS
#define FServer_MAX_POST_ARGS 32
#endif

#define __STR(a) #a
#define _STR(a) __STR(a)
static constexpr const char* HTTP_METHOD_STRINGS[] = {
#define XX(num, name, string) _STR(name),
    HTTP_METHOD_MAP(XX)
#undef XX
};

static const char CONTENT_TYPE_HEADER[] PROGMEM = "Content-Type";
static const char FILENAME_PARAMETER[] PROGMEM = "filename";
static constexpr char BOUNDARY_PARAMETER[] = "boundary";

/**
 * @brief Зчитує невід'ємну довжину тіла HTTP-запиту.
 *
 * @param text Значення заголовка Content-Length.
 * @param[out] length Довжина тіла.
 * @return true Якщо значення коректне і вміщується в int; false інакше.
 */
static bool parseContentLength(const String& text, int& length)
{
  if (text.length() == 0)
    return false;

  int result = 0;
  for (size_t i = 0; i < text.length(); ++i)
  {
    const char digit = text[i];
    if (digit < '0' || digit > '9' || result > (INT_MAX - (digit - '0')) / 10)
      return false;

    result = result * 10 + digit - '0';
  }
  length = result;
  return true;
}

/**
 * @brief Знаходить межу multipart серед параметрів Content-Type.
 *
 * @param content_type Значення заголовка.
 * @param[out] boundary Значення параметра boundary без лапок.
 * @return true Якщо непорожню межу знайдено; false інакше.
 */
static bool parseMultipartBoundary(const String& content_type, String& boundary)
{
  int separator = content_type.indexOf(';');
  while (separator >= 0)
  {
    const int start = separator + 1;
    const int equals = content_type.indexOf('=', start);
    const int next_separator = content_type.indexOf(';', start);
    if (equals < 0 || (next_separator >= 0 && next_separator < equals))
    {
      separator = next_separator;
      continue;
    }

    String name = content_type.substring(start, equals);
    name.trim();
    int value_start = equals + 1;
    while (content_type.charAt(value_start) == ' ' || content_type.charAt(value_start) == '\t')
      ++value_start;

    String value;
    if (content_type.charAt(value_start) == '"')
    {
      int end = value_start + 1;
      while (static_cast<size_t>(end) < content_type.length() && content_type.charAt(end) != '"')
      {
        char character = content_type.charAt(end++);
        if (character == '\\')
        {
          if (static_cast<size_t>(end) >= content_type.length())
            return false;

          character = content_type.charAt(end++);
        }
        if (!value.concat(character))
          return false;
      }
      if (static_cast<size_t>(end) >= content_type.length())
        return false;

      separator = content_type.indexOf(';', end + 1);
    }
    else
    {
      separator = content_type.indexOf(';', value_start);
      value = separator < 0 ? content_type.substring(value_start) : content_type.substring(value_start, separator);
      value.trim();
    }
    if (name.equalsIgnoreCase(BOUNDARY_PARAMETER))
    {
      boundary = value;
      return !boundary.isEmpty();
    }
  }
  return false;
}

static char* readBytesWithTimeout(NetworkClient& client, size_t maxLength, size_t& dataLength, int timeout_ms)
{
  char* buf = nullptr;
  dataLength = 0;
  while (dataLength < maxLength)
  {
    int tries = timeout_ms;
    size_t newLength;
    while (!(newLength = client.available()) && tries--)
    {
      delay(1);
    }
    if (!newLength)
    {
      break;
    }
    if (newLength > maxLength - dataLength)
      newLength = maxLength - dataLength;

    if (!buf)
    {
      buf = (char*)malloc(newLength + 1);
      if (!buf)
      {
        return nullptr;
      }
    }
    else
    {
      char* newBuf = (char*)realloc(buf, dataLength + newLength + 1);
      if (!newBuf)
      {
        free(buf);
        return nullptr;
      }
      buf = newBuf;
    }
    const size_t received = client.readBytes(buf + dataLength, newLength);
    dataLength += received;
    buf[dataLength] = '\0';
    if (received != newLength)
      break;
  }
  return buf;
}

namespace pixeler
{
  bool HttpServer::parseRawBody(NetworkClient& client)
  {
    _currentRaw.reset(new HTTPRaw());
    _currentRaw->status = RAW_START;
    _currentRaw->totalSize = 0;
    _currentRaw->currentSize = 0;
    _currentHandler->raw(*this, _currentUri, *_currentRaw);
    _currentRaw->status = RAW_WRITE;

    while (_currentRaw->totalSize < static_cast<size_t>(_clientContentLength))
    {
      const size_t read_len = std::min(static_cast<size_t>(_clientContentLength) - _currentRaw->totalSize, static_cast<size_t>(HTTP_RAW_BUFLEN));
      _currentRaw->currentSize = client.readBytes(_currentRaw->buf, read_len);
      _currentRaw->totalSize += _currentRaw->currentSize;
      if (_currentRaw->currentSize == 0)
      {
        _currentRaw->status = RAW_ABORTED;
        _currentHandler->raw(*this, _currentUri, *_currentRaw);
        return false;
      }
      _currentHandler->raw(*this, _currentUri, *_currentRaw);
    }
    _currentRaw->status = RAW_END;
    _currentHandler->raw(*this, _currentUri, *_currentRaw);
    return true;
  }

  bool HttpServer::_parseRequest(NetworkClient& client)
  {
    delete[] _postArgs;
    _postArgs = nullptr;
    _postArgsLen = 0;
    _hostHeader = String();

    // Read the first line of HTTP request
    String req = client.readStringUntil('\r');
    client.readStringUntil('\n');
    // reset header value
    if (_collectAllHeaders)
    {
      // clear previous headers
      collectAllHeaders();
    }
    else
    {
      // clear previous headers
      for (RequestArgument* header = _currentHeaders; header; header = header->next)
      {
        header->value = String();
      }
    }

    // First line of HTTP request looks like "GET /path HTTP/1.1"
    // Retrieve the "/path" part by finding the spaces
    int addr_start = req.indexOf(' ');
    int addr_end = req.indexOf(' ', addr_start + 1);
    if (addr_start == -1 || addr_end == -1)
    {
      log_e("Invalid request: %s", req.c_str());
      return false;
    }

    String methodStr = req.substring(0, addr_start);
    String url = req.substring(addr_start + 1, addr_end);
    String versionEnd = req.substring(addr_end + 8);
    _currentVersion = atoi(versionEnd.c_str());
    String searchStr;
    int hasSearch = url.indexOf('?');
    if (hasSearch != -1)
    {
      searchStr = url.substring(hasSearch + 1);
      url = url.substring(0, hasSearch);
    }
    _currentUri = url;
    _chunked = false;
    _clientContentLength = 0;  // not known yet, or invalid

    HTTPMethod method = HTTP_ANY;
    size_t num_methods = sizeof(HTTP_METHOD_STRINGS) / sizeof(HTTP_METHOD_STRINGS[0]);
    for (size_t i = 0; i < num_methods; i++)
    {
      if (methodStr == HTTP_METHOD_STRINGS[i])
      {
        method = (HTTPMethod)i;
        break;
      }
    }
    if (method == HTTP_ANY)
    {
      log_e("Unknown HTTP Method: %s", methodStr.c_str());
      return false;
    }
    _currentMethod = method;

    log_v("method: %s url: %s search: %s", methodStr.c_str(), url.c_str(), searchStr.c_str());

    // attach handler
    ReqHandler* handler;
    for (handler = _firstHandler; handler; handler = handler->next())
    {
      if (handler->canHandle(*this, _currentMethod, _currentUri))
      {
        break;
      }
    }
    _currentHandler = handler;

    // below is needed only when POST type request
    if (method == HTTP_POST || method == HTTP_PUT || method == HTTP_PATCH || method == HTTP_DELETE)
    {
      String boundaryStr;
      String headerName;
      String headerValue;
      bool isForm = false;
      bool isEncoded = false;
      // parse headers
      while (1)
      {
        req = client.readStringUntil('\r');
        client.readStringUntil('\n');
        if (req == "")
        {
          break;  // no moar headers
        }
        int headerDiv = req.indexOf(':');
        if (headerDiv == -1)
        {
          break;
        }
        headerName = req.substring(0, headerDiv);
        headerValue = req.substring(headerDiv + 1);
        headerValue.trim();
        _collectHeader(headerName.c_str(), headerValue.c_str());

        if (headerName.equalsIgnoreCase(FPSTR(CONTENT_TYPE_HEADER)))
        {
          using namespace mime;
          if (headerValue.startsWith(FPSTR(mimeTable[txt].mimeType)))
          {
            isForm = false;
          }
          else if (headerValue.startsWith(F("application/x-www-form-urlencoded")))
          {
            isForm = false;
            isEncoded = true;
          }
          else if (headerValue.startsWith(F("multipart/")))
          {
            if (!parseMultipartBoundary(headerValue, boundaryStr))
              return false;

            isForm = true;
          }
        }
        else if (headerName.equalsIgnoreCase(F("Content-Length")))
        {
          if (!parseContentLength(headerValue, _clientContentLength))
            return false;
        }
        else if (headerName.equalsIgnoreCase(F("Host")))
        {
          _hostHeader = headerValue;
        }
      }

      if (!isForm && _currentHandler && _currentHandler->canRaw(*this, _currentUri))
      {
        _parseArguments(searchStr);
        log_v("Parse raw");
        if (!parseRawBody(client))
          return false;

        log_v("Finish Raw");
      }
      else if (!isForm)
      {
        size_t plainLength;
        char* plainBuf = readBytesWithTimeout(client, _clientContentLength, plainLength, HTTP_MAX_POST_WAIT);
        if (plainLength < (size_t)_clientContentLength)
        {
          free(plainBuf);
          return false;
        }
        if (_clientContentLength > 0)
        {
          if (isEncoded)
          {
            // url encoded form
            if (searchStr != "")
            {
              searchStr += '&';
            }
            searchStr += plainBuf;
          }
          _parseArguments(searchStr);
          if (!isEncoded)
          {
            // plain post json or other data
            RequestArgument& arg = _currentArgs[_currentArgCount++];
            arg.key = F("plain");
            arg.value = String(plainBuf);
          }

          log_v("Plain: %s", plainBuf);
          free(plainBuf);
        }
        else
        {
          // No content - but we can still have arguments in the URL.
          _parseArguments(searchStr);
        }
      }
      else
      {
        // it IS a form
        _parseArguments(searchStr);
        if (!_parseForm(client, boundaryStr, _clientContentLength))
        {
          return false;
        }
      }
    }
    else
    {
      String headerName;
      String headerValue;
      // parse headers
      while (1)
      {
        req = client.readStringUntil('\r');
        client.readStringUntil('\n');
        if (req == "")
        {
          break;  // no moar headers
        }
        int headerDiv = req.indexOf(':');
        if (headerDiv == -1)
        {
          break;
        }
        headerName = req.substring(0, headerDiv);
        headerValue = req.substring(headerDiv + 1);
        headerValue.trim();
        _collectHeader(headerName.c_str(), headerValue.c_str());

        if (headerName.equalsIgnoreCase("Host"))
        {
          _hostHeader = headerValue;
        }
      }
      _parseArguments(searchStr);
    }
    client.clear();

    log_v("Request: %s", url.c_str());
    log_v(" Arguments: %s", searchStr.c_str());

    return true;
  }

  bool HttpServer::_collectHeader(const char* headerName, const char* headerValue)
  {
    RequestArgument* last = nullptr;
    for (RequestArgument* header = _currentHeaders; header; header = header->next)
    {
      if (header->next == nullptr)
      {
        last = header;
      }
      if (header->key.equalsIgnoreCase(headerName))
      {
        header->value = headerValue;
        log_v("header collected: %s: %s", headerName, headerValue);
        return true;
      }
    }
    assert(last);
    if (_collectAllHeaders)
    {
      last->next = new RequestArgument();
      last->next->key = headerName;
      last->next->value = headerValue;
      _headerKeysCount++;
      log_v("header collected: %s: %s", headerName, headerValue);
      return true;
    }

    log_v("header skipped: %s: %s", headerName, headerValue);

    return false;
  }

  void HttpServer::_parseArguments(const String& data)
  {
    log_v("args: %s", data.c_str());
    if (_currentArgs)
    {
      delete[] _currentArgs;
    }
    _currentArgs = 0;
    if (data.length() == 0)
    {
      _currentArgCount = 0;
      _currentArgs = new RequestArgument[1];
      return;
    }
    _currentArgCount = 1;

    for (int i = 0; i < (int)data.length();)
    {
      i = data.indexOf('&', i);
      if (i == -1)
      {
        break;
      }
      ++i;
      ++_currentArgCount;
    }
    log_v("args count: %d", _currentArgCount);

    _currentArgs = new RequestArgument[_currentArgCount + 1];
    int pos = 0;
    int iarg;
    for (iarg = 0; iarg < _currentArgCount;)
    {
      int equal_sign_index = data.indexOf('=', pos);
      int next_arg_index = data.indexOf('&', pos);
      log_v("pos %d =@%d &@%d", pos, equal_sign_index, next_arg_index);
      if ((equal_sign_index == -1) || ((equal_sign_index > next_arg_index) && (next_arg_index != -1)))
      {
        log_e("arg missing value: %d", iarg);
        if (next_arg_index == -1)
        {
          break;
        }
        pos = next_arg_index + 1;
        continue;
      }
      RequestArgument& arg = _currentArgs[iarg];
      arg.key = urlDecode(data.substring(pos, equal_sign_index));
      arg.value = urlDecode(data.substring(equal_sign_index + 1, next_arg_index));
      log_v("arg %d key: %s value: %s", iarg, arg.key.c_str(), arg.value.c_str());
      ++iarg;
      if (next_arg_index == -1)
      {
        break;
      }
      pos = next_arg_index + 1;
    }
    _currentArgCount = iarg;
    log_v("args count: %d", _currentArgCount);
  }

  void HttpServer::_uploadWriteByte(uint8_t b)
  {
    if (_currentUpload->currentSize == HTTP_UPLOAD_BUFLEN)
    {
      if (_currentHandler && _currentHandler->canUpload(*this, _currentUri))
      {
        _currentHandler->upload(*this, _currentUri, *_currentUpload);
      }
      _currentUpload->totalSize += _currentUpload->currentSize;
      _currentUpload->currentSize = 0;
    }
    _currentUpload->buf[_currentUpload->currentSize++] = b;
  }

  int HttpServer::_uploadReadByte(NetworkClient& client)
  {
    int res = client.read();

    if (res < 0)
    {
      // keep trying until you either read a valid byte or timeout
      const unsigned long startMillis = millis();
      const long timeoutIntervalMillis = client.getTimeout();
      bool timedOut = false;
      for (;;)
      {
        if (!client.connected())
        {
          return -1;
        }
        // loosely modeled after blinkWithoutDelay pattern
        while (!timedOut && !client.available() && client.connected())
        {
          delay(2);
          timedOut = (millis() - startMillis) >= timeoutIntervalMillis;
        }

        res = client.read();
        if (res >= 0)
        {
          return res;  // exit on a valid read
        }
        // NOTE: it is possible to get here and have all of the following
        //       assertions hold true
        //
        //       -- client.available() > 0
        //       -- client.connected == true
        //       -- res == -1
        //
        //       a simple retry strategy overcomes this which is to say the
        //       assertion is not permanent, but the reason that this works
        //       is elusive, and possibly indicative of a more subtle underlying
        //       issue

        timedOut = (millis() - startMillis) >= timeoutIntervalMillis;
        if (timedOut)
        {
          return res;  // exit on a timeout
        }
      }
    }

    return res;
  }

  int HttpServer::readFormByte(NetworkClient& client, uint32_t& remaining)
  {
    if (!remaining)
      return -1;

    const int value = _uploadReadByte(client);
    if (value >= 0)
      --remaining;

    return value;
  }

  bool HttpServer::readFormLine(NetworkClient& client, uint32_t& remaining, String& line, bool allow_final)
  {
    line = String();
    int value = 0;
    while ((value = readFormByte(client, remaining)) >= 0 && value != '\r')
      if (!line.concat(static_cast<char>(value)))
        return false;

    if (value < 0)
      return allow_final && remaining == 0 && line.endsWith("--");

    while ((value = readFormByte(client, remaining)) >= 0 && value != '\n')
    {
    }
    return value == '\n';
  }

  bool HttpServer::readFormFile(NetworkClient& client, const String& boundary, uint32_t& remaining,
                                const String& name, const String& filename, const String& type, bool& last)
  {
    _currentUpload.reset(new HTTPUpload());
    _currentUpload->status = UPLOAD_FILE_START;
    _currentUpload->name = name;
    _currentUpload->filename = filename;
    _currentUpload->type = type;
    _currentUpload->totalSize = 0;
    _currentUpload->currentSize = 0;
    log_v("Start File: %s Type: %s", filename.c_str(), type.c_str());
    if (_currentHandler && _currentHandler->canUpload(*this, _currentUri))
      _currentHandler->upload(*this, _currentUri, *_currentUpload);

    _currentUpload->status = UPLOAD_FILE_WRITE;
    const String delimiter = "\r\n--" + boundary;
    if (delimiter.length() != boundary.length() + 4)
      return _parseFormUploadAborted();

    const char* delimiter_data = delimiter.c_str();
    const size_t delimiter_size = delimiter.length();
    size_t matched = 0;
    char pending[4];
    while (true)
    {
      const int value = readFormByte(client, remaining);
      if (value < 0)
        return _parseFormUploadAborted();

      const char byte = static_cast<char>(value);
      if (byte == delimiter_data[matched])
      {
        if (++matched == delimiter_size)
        {
          const int first = readFormByte(client, remaining);
          const int second = readFormByte(client, remaining);
          if (first < 0 || second < 0)
            return _parseFormUploadAborted();

          if (first == '\r' && second == '\n')
          {
            last = false;
            break;
          }

          pending[0] = static_cast<char>(first);
          pending[1] = static_cast<char>(second);
          uint8_t pending_count = 2;
          if (first == '-' && second == '-')
          {
            if (!remaining)
            {
              last = true;
              break;
            }
            const int third = readFormByte(client, remaining);
            if (third < 0)
              return _parseFormUploadAborted();

            pending[pending_count++] = static_cast<char>(third);
            if (third == '\r')
            {
              const int fourth = readFormByte(client, remaining);
              if (fourth < 0)
                return _parseFormUploadAborted();

              pending[pending_count++] = static_cast<char>(fourth);
              if (fourth == '\n')
              {
                last = true;
                break;
              }
            }
          }
          for (size_t i = 0; i < matched; ++i)
            _uploadWriteByte(delimiter_data[i]);

          matched = 0;
          for (uint8_t i = 0; i < pending_count; ++i)
          {
            const char pending_byte = pending[i];
            if (pending_byte == delimiter_data[matched])
            {
              ++matched;
            }
            else
            {
              for (size_t j = 0; j < matched; ++j)
                _uploadWriteByte(delimiter_data[j]);

              if (pending_byte == delimiter_data[0])
                matched = 1;
              else
              {
                _uploadWriteByte(pending_byte);
                matched = 0;
              }
            }
          }
        }
      }
      else
      {
        for (size_t i = 0; i < matched; ++i)
          _uploadWriteByte(delimiter_data[i]);

        if (byte == delimiter_data[0])
          matched = 1;
        else
        {
          _uploadWriteByte(byte);
          matched = 0;
        }
      }
    }
    if (_currentHandler && _currentHandler->canUpload(*this, _currentUri))
      _currentHandler->upload(*this, _currentUri, *_currentUpload);

    _currentUpload->totalSize += _currentUpload->currentSize;
    _currentUpload->status = UPLOAD_FILE_END;
    if (_currentHandler && _currentHandler->canUpload(*this, _currentUri))
      _currentHandler->upload(*this, _currentUri, *_currentUpload);

    log_v("End File: %s Type: %s Size: %d", filename.c_str(), type.c_str(), (int)_currentUpload->totalSize);
    return true;
  }

  bool HttpServer::_parseForm(NetworkClient& client, const String& boundary, uint32_t len)
  {
    log_v("Parse Form: Boundary: %s Length: %u", boundary.c_str(), len);
    const String delimiter = "--" + boundary;
    const String final_delimiter = delimiter + "--";
    if (delimiter.length() != boundary.length() + 2 || final_delimiter.length() != delimiter.length() + 2)
      return false;

    String line;
    int retry = 0;
    do
    {
      if (!readFormLine(client, len, line))
        return false;
      ++retry;
    } while (line.length() == 0 && retry < 3);

    // start reading the form
    if (line == delimiter)
    {
      if (_postArgs)
      {
        delete[] _postArgs;
      }
      _postArgs = new RequestArgument[FServer_MAX_POST_ARGS];
      _postArgsLen = 0;
      while (1)
      {
        String argName;
        String argValue;
        String argType;
        String argFilename;
        bool argIsFile = false;

        if (!readFormLine(client, len, line))
          return false;

        if (line.length() > (size_t)19 && line.substring(0, 19).equalsIgnoreCase(F("Content-Disposition")))
        {
          int nameStart = line.indexOf('=');
          if (nameStart != -1)
          {
            argName = line.substring(nameStart + 2);
            nameStart = argName.indexOf('=');
            if (nameStart == -1)
            {
              argName = argName.substring(0, argName.length() - 1);
            }
            else
            {
              argFilename = argName.substring(nameStart + 2, argName.length() - 1);
              argName = argName.substring(0, argName.indexOf('"'));
              argIsFile = true;
              log_v("PostArg FileName: %s", argFilename.c_str());
              // use GET to set the filename if uploading using blob
              if (argFilename == F("blob") && hasArg(FPSTR(FILENAME_PARAMETER)))
              {
                argFilename = arg(FPSTR(FILENAME_PARAMETER));
              }
            }
            log_v("PostArg Name: %s", argName.c_str());
            using namespace mime;
            argType = FPSTR(mimeTable[txt].mimeType);
            if (!readFormLine(client, len, line))
              return false;
            while (line.length() > 0)
            {
              if (line.length() > (size_t)12 && line.substring(0, 12).equalsIgnoreCase(FPSTR(CONTENT_TYPE_HEADER)))
              {
                argType = line.substring(line.indexOf(':') + 2);
              }
              // skip over any other headers
              if (!readFormLine(client, len, line))
                return false;
            }
            log_v("PostArg Type: %s", argType.c_str());
            if (!argIsFile)
            {
              while (1)
              {
                if (!readFormLine(client, len, line, true))
                  return false;

                if (line == delimiter || line == final_delimiter)
                {
                  break;
                }
                if (argValue.length() > 0 && !argValue.concat('\n'))
                  return false;
                if (!argValue.concat(line))
                  return false;
              }
              log_v("PostArg Value: %s", argValue.c_str());

              RequestArgument& arg = _postArgs[_postArgsLen++];
              arg.key = argName;
              arg.value = argValue;

              if (line == final_delimiter)
              {
                log_v("Done Parsing POST");
                break;
              }
              else if (_postArgsLen >= FServer_MAX_POST_ARGS)
              {
                log_e("Too many PostArgs (max: %d) in request.", FServer_MAX_POST_ARGS);
                return false;
              }
            }
            else
            {
              bool last = false;
              if (!readFormFile(client, boundary, len, argName, argFilename, argType, last))
                return false;

              if (last)
              {
                log_v("Done Parsing POST");
                break;
              }
              continue;
            }
          }
        }
      }

      int iarg;
      int totalArgs = ((FServer_MAX_POST_ARGS - _postArgsLen) < _currentArgCount) ? (FServer_MAX_POST_ARGS - _postArgsLen) : _currentArgCount;
      for (iarg = 0; iarg < totalArgs; iarg++)
      {
        RequestArgument& arg = _postArgs[_postArgsLen++];
        arg.key = _currentArgs[iarg].key;
        arg.value = _currentArgs[iarg].value;
      }
      if (_currentArgs)
      {
        delete[] _currentArgs;
        _currentArgs = nullptr;
      }
      if (_postArgsLen > 0)
      {
        const size_t count = static_cast<size_t>(_postArgsLen);
        _currentArgs = new RequestArgument[count];
        for (iarg = 0; iarg < _postArgsLen; iarg++)
        {
          RequestArgument& arg = _currentArgs[iarg];
          arg.key = _postArgs[iarg].key;
          arg.value = _postArgs[iarg].value;
        }
        _currentArgCount = iarg;
      }
      else
      {
        _currentArgCount = 0;
      }
      if (_postArgs)
      {
        delete[] _postArgs;
        _postArgs = nullptr;
        _postArgsLen = 0;
      }
      return true;
    }
    log_e("Error: line: %s", line.c_str());
    return false;
  }

  String HttpServer::urlDecode(const String& text)
  {
    String decoded;
    char temp[] = "0x00";
    unsigned int len = text.length();
    unsigned int i = 0;
    while (i < len)
    {
      char decodedChar;
      char encodedChar = text.charAt(i++);
      if ((encodedChar == '%') && (i + 1 < len))
      {
        temp[2] = text.charAt(i++);
        temp[3] = text.charAt(i++);

        decodedChar = strtol(temp, NULL, 16);
      }
      else
      {
        if (encodedChar == '+')
        {
          decodedChar = ' ';
        }
        else
        {
          decodedChar = encodedChar;  // normal ascii char
        }
      }
      decoded += decodedChar;
    }
    return decoded;
  }

  bool HttpServer::_parseFormUploadAborted()
  {
    _currentUpload->status = UPLOAD_FILE_ABORTED;
    if (_currentHandler && _currentHandler->canUpload(*this, _currentUri))
    {
      _currentHandler->upload(*this, _currentUri, *_currentUpload);
    }
    return false;
  }
}  // namespace pixeler
