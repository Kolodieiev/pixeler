#include "Audio.h"
#include "manager/WiFiManager.h"
#include "util/string_util.h"

using namespace pixeler;

static constexpr uint16_t CHUNK_HEADER_MAX_LENGTH = 1024;
static constexpr uint32_t CHUNK_HEADER_TIMEOUT_MS = 2000;
static constexpr uint16_t PLAYLIST_READ_BUDGET = 1024;
static constexpr size_t OGG_PROBE_LENGTH = 67;

enum : uint8_t
{
  CHUNK_SIZE,
  CHUNK_EXTENSION,
  CHUNK_SIZE_LF,
  CHUNK_DATA_CR,
  CHUNK_DATA_LF
};

void Audio::setConnectionTimeout(uint16_t timeout_ms, uint16_t timeout_ms_ssl)
{
  if (timeout_ms)
    m_timeout_ms = timeout_ms;
  if (timeout_ms_ssl)
    m_timeout_ms_ssl = timeout_ms_ssl;
}

bool Audio::connecttohost(const char* host, const char* user, const char* pwd)
{  // user and pwd for authentification only, can be empty

  if (!_is_initialized)
  {
    log_e("Audio is not initialized");
    return false;
  }

  if (!_wifi.isEnabled() || !_wifi.isConnected())
  {
    log_e("Не підключено до мережі");
    return false;
  }

  bool res = false;           // return value
  char* c_host = NULL;        // copy of host
  uint16_t lenHost = 0;       // length of hostname
  uint16_t port = 0;          // port number
  size_t authLen = 0;         // length of authorization
  int16_t pos_slash = 0;      // position of "/" in hostname
  int16_t pos_colon = 0;      // position of ":" in hostname
  int16_t pos_ampersand = 0;  // position of "&" in hostname
  uint32_t timestamp = 0;     // timeout surveillance
  uint16_t hostwoext_begin = 0;

  char* authorization = NULL;
  char* to_encode = NULL;
  char* rqh = NULL;  // request header
  char* h_host = NULL;

  //    https://edge.live.mp3.mdn.newmedia.nacamar.net:8000/ps-charivariwb/livestream.mp3;&user=ps-charivariwb;&pwd=ps-charivariwb-------
  //        |   |                                     |    |                              |
  //        |   |                                     |    |                              |             (query string)
  //    ssl?|   |<-----host without extension-------->|port|<----- --extension----------->|<-first parameter->|<-second parameter->.......

  if (xSemaphoreTakeRecursive(mutex_playAudioData, pdMS_TO_TICKS(300)) != pdTRUE)
  {
    log_e("Failed to lock audio mutex");
    return false;
  }

  // optional basic authorization
  if (user && pwd)
  {
    const size_t user_length = strlen(user);
    const size_t password_length = strlen(pwd);
    if (user_length > UINT16_MAX - 1 || password_length > UINT16_MAX - 1 - user_length)
    {
      log_e("Authorization is too long");
      goto exit;
    }
    authLen = user_length + password_length;
  }
  authorization = x_ps_malloc(base64_encode_expected_len(authLen + 1) + 1);
  if (!authorization)
    goto exit;

  authorization[0] = '\0';
  if (authLen > 0)
  {
    to_encode = x_ps_malloc(authLen + 2);
    if (!to_encode)
      goto exit;

    snprintf(to_encode, authLen + 2, "%s:%s", user, pwd);
    b64encode(to_encode, authLen + 1, authorization);
  }

  if (host == NULL)
  {
    log_i("Hostaddress is empty");
    stopSong();
    goto exit;
  }
  if (strlen(host) > 2048)
  {
    log_i("Hostaddress is too long");
    stopSong();
    goto exit;
  }  // max length in Chrome DevTools

  c_host = x_ps_strdup(host);  // make a copy
  if (!c_host)
    goto exit;
  h_host = urlencode(c_host, true);
  if (!h_host)
    goto exit;

  trim(h_host);  // remove leading and trailing spaces
  lenHost = strlen(h_host);

  if (!startsWith(h_host, "http://") && !startsWith(h_host, "https://"))
  {
    log_i("Hostaddress is not valid");
    stopSong();
    goto exit;
  }

  if (startsWith(h_host, "https"))
  {
    m_f_ssl = true;
    hostwoext_begin = 8;
    port = 443;
  }
  else
  {
    m_f_ssl = false;
    hostwoext_begin = 7;
    port = 80;
  }
  if (!h_host[hostwoext_begin] || h_host[hostwoext_begin] == '/')
    goto exit;

  // In the URL there may be an extension, like noisefm.ru:8000/play.m3u&t=.m3u
  pos_slash = indexOf(h_host, "/", hostwoext_begin);  // position of "/" in hostname
  pos_colon = indexOf(h_host, ":", hostwoext_begin);
  if (pos_colon > 0 && (pos_slash > 0 && pos_colon > pos_slash))
    pos_colon = -1;
  if (pos_colon > 0 && isalpha(static_cast<unsigned char>(h_host[pos_colon + 1])))
    pos_colon = -1;                                       // no portnumber follows
  pos_ampersand = indexOf(h_host, "&", hostwoext_begin);  // position of "&" in hostname

  if (pos_slash > 0)
    h_host[pos_slash] = '\0';
  if ((pos_colon > 0) && ((pos_ampersand == -1) || (pos_ampersand > pos_colon)))
  {
    port = atoi(h_host + pos_colon + 1);  // Get portnumber as integer
    h_host[pos_colon] = '\0';
  }
  if (!setDefaults())
  {
    log_e("Failed to initialize input buffer");
    goto exit;
  }
  rqh = x_ps_calloc(lenHost + strlen(authorization) + 330, 1);  // http request header
  if (!rqh)
  {
    log_i("out of memory");
    stopSong();
    goto exit;
  }

  strcat(rqh, "GET /");
  if (pos_slash > 0)
  {
    strcat(rqh, h_host + pos_slash + 1);
  }
  strcat(rqh, " HTTP/1.1\r\n");
  strcat(rqh, "Host: ");
  strcat(rqh, h_host + hostwoext_begin);
  strcat(rqh, "\r\n");
  strcat(rqh, "Icy-MetaData:1\r\n");
  strcat(rqh, "Icy-MetaData:2\r\n");
  strcat(rqh, "Accept:*/*\r\n");
  strcat(rqh, "User-Agent: VLC/3.0.21 LibVLC/3.0.21 AppleWebKit/537.36 (KHTML, like Gecko)\r\n");
  if (authLen > 0)
  {
    strcat(rqh, "Authorization: Basic ");
    strcat(rqh, authorization);
    strcat(rqh, "\r\n");
  }
  strcat(rqh, "Accept-Encoding: identity;q=1,*;q=0\r\n");
  strcat(rqh, "Connection: keep-alive\r\n\r\n");

  if (m_f_ssl)
  {
    _client = static_cast<WiFiClient*>(&clientsecure);
  }
  else
  {
    _client = static_cast<WiFiClient*>(&client);
  }

  timestamp = millis();
  _client->setTimeout(m_f_ssl ? m_timeout_ms_ssl : m_timeout_ms);

  log_i("connect to: \"%s\" on port %d path \"/%s\"", h_host + hostwoext_begin, port, h_host + pos_slash + 1);
  res = _client->connect(h_host + hostwoext_begin, port);

  if (pos_slash > 0)
    h_host[pos_slash] = '/';
  if (pos_colon > 0)
    h_host[pos_colon] = ':';

  m_expectedCodec = CODEC_NONE;
  m_expectedPlsFmt = FORMAT_NONE;

  if (res)
  {
    uint32_t dt = millis() - timestamp;
    x_ps_free(&m_lastHost);
    m_lastHost = c_host;
    c_host = nullptr;
    log_i("%s has been established in %lu ms, free Heap: %lu bytes", m_f_ssl ? "SSL" : "Connection", (long unsigned int)dt, (long unsigned int)ESP.getFreeHeap());
    m_f_running = true;
    _client->print(rqh);
    if (endsWith(h_host, ".mp3"))
      m_expectedCodec = CODEC_MP3;
    if (endsWith(h_host, ".aac"))
      m_expectedCodec = CODEC_AAC;
    if (endsWith(h_host, ".wav"))
      m_expectedCodec = CODEC_WAV;
    if (endsWith(h_host, ".m4a"))
      m_expectedCodec = CODEC_M4A;
    if (endsWith(h_host, ".ogg"))
      m_expectedCodec = CODEC_OGG;
    if (endsWith(h_host, ".flac"))
      m_expectedCodec = CODEC_FLAC;
    if (endsWith(h_host, "-flac"))
      m_expectedCodec = CODEC_FLAC;
    if (endsWith(h_host, ".asx"))
      m_expectedPlsFmt = FORMAT_ASX;
    if (endsWith(h_host, ".m3u"))
      m_expectedPlsFmt = FORMAT_M3U;
    if (endsWith(h_host, ".pls"))
      m_expectedPlsFmt = FORMAT_PLS;
    if (indexOf(h_host, ".m3u8") >= 0)
    {
      m_expectedPlsFmt = FORMAT_M3U8;
    }

    m_dataMode = HTTP_RESPONSE_HEADER;  // Handle header
    m_streamType = ST_WEBSTREAM;
  }
  else
  {
    log_i("Request %s failed!", c_host);
    m_f_running = false;
  }

exit:
  xSemaphoreGiveRecursive(mutex_playAudioData);
  x_ps_free(&c_host);
  x_ps_free(&h_host);
  x_ps_free(&rqh);
  x_ps_free(&authorization);
  x_ps_free(&to_encode);
  return res;
}

bool Audio::httpPrint(const char* host)
{
  // user and pwd for authentification only, can be empty
  if (!m_f_running)
    return false;
  if (host == NULL)
  {
    log_i("Hostaddress is empty");
    stopSong();
    return false;
  }
  if (!startsWith(host, "http://") && !startsWith(host, "https://"))
    return false;

  char* h_host = NULL;  // pointer of l_host without http:// or https://

  if (startsWith(host, "https"))
    m_f_ssl = true;
  else
    m_f_ssl = false;

  if (m_f_ssl)
    h_host = strdup(host + 8);
  else
    h_host = strdup(host + 7);

  if (!h_host)
    return false;

  int16_t pos_slash;      // position of "/" in hostname
  int16_t pos_colon;      // position of ":" in hostname
  int16_t pos_ampersand;  // position of "&" in hostname
  uint16_t port = 80;     // port number

  // In the URL there may be an extension, like noisefm.ru:8000/play.m3u&t=.m3u
  pos_slash = indexOf(h_host, "/", 0);
  pos_colon = indexOf(h_host, ":", 0);
  if (pos_colon >= 0 && isalpha(static_cast<unsigned char>(h_host[pos_colon + 1])))
    pos_colon = -1;  // no portnumber follows
  pos_ampersand = indexOf(h_host, "&", 0);

  char* hostwoext = NULL;  // "skonto.ls.lv:8002" in "skonto.ls.lv:8002/mp3"
  char* extension = NULL;  // "/mp3" in "skonto.ls.lv:8002/mp3"

  if (pos_slash > 1)
  {
    hostwoext = (char*)malloc(pos_slash + 1);
    if (!hostwoext)
    {
      free(h_host);
      return false;
    }
    memcpy(hostwoext, h_host, pos_slash);
    hostwoext[pos_slash] = '\0';
    extension = urlencode(h_host + pos_slash, true);
  }
  else
  {  // url has no extension
    hostwoext = strdup(h_host);
    extension = strdup("/");
  }

  if (!hostwoext || !extension)
  {
    free(hostwoext);
    free(extension);
    free(h_host);
    return false;
  }

  if (pos_colon >= 0 && static_cast<size_t>(pos_colon) < strlen(hostwoext) &&
      (pos_ampersand == -1 || pos_ampersand > pos_colon))
  {
    port = atoi(h_host + pos_colon + 1);  // Get portnumber as integer
    hostwoext[pos_colon] = '\0';          // Host without portnumber
  }

  char* rqh = x_ps_malloc(strlen(hostwoext) + strlen(extension) + 330);
  if (!rqh)
  {
    free(hostwoext);
    free(extension);
    free(h_host);
    return false;
  }
  rqh[0] = '\0';

  strcat(rqh, "GET ");
  strcat(rqh, extension);
  strcat(rqh, " HTTP/1.1\r\n");
  strcat(rqh, "Host: ");
  strcat(rqh, hostwoext);
  strcat(rqh, "\r\n");
  strcat(rqh, "Accept: */*\r\n");
  strcat(rqh, "User-Agent: VLC/3.0.21 LibVLC/3.0.21 AppleWebKit/537.36 (KHTML, like Gecko)\r\n");
  strcat(rqh, "Accept-Encoding: identity;q=1,*;q=0\r\n");
  strcat(rqh, "Connection: keep-alive\r\n\r\n");

  log_i("next URL: \"%s\"", host);

  if (!_client->connected())
  {
    if (m_f_ssl)
    {
      _client = static_cast<WiFiClient*>(&clientsecure);
      if (m_f_ssl && port == 80)
        port = 443;
    }
    else
    {
      _client = static_cast<WiFiClient*>(&client);
    }
    log_i("The host has disconnected, reconnecting");
    if (!_client->connect(hostwoext, port))
    {
      log_e("connection lost");
      stopSong();
      x_ps_free(&hostwoext);
      x_ps_free(&extension);
      x_ps_free(&h_host);
      x_ps_free(&rqh);
      return false;
    }
  }
  _client->print(rqh);

  if (endsWith(extension, ".mp3"))
    m_expectedCodec = CODEC_MP3;
  else if (endsWith(extension, ".aac"))
    m_expectedCodec = CODEC_AAC;
  else if (endsWith(extension, ".wav"))
    m_expectedCodec = CODEC_WAV;
  else if (endsWith(extension, ".m4a"))
    m_expectedCodec = CODEC_M4A;
  else if (endsWith(extension, ".flac"))
    m_expectedCodec = CODEC_FLAC;
  else
    m_expectedCodec = CODEC_NONE;

  if (endsWith(extension, ".asx"))
    m_expectedPlsFmt = FORMAT_ASX;
  else if (endsWith(extension, ".m3u"))
    m_expectedPlsFmt = FORMAT_M3U;
  else if (indexOf(extension, ".m3u8") >= 0)
    m_expectedPlsFmt = FORMAT_M3U8;
  else if (endsWith(extension, ".pls"))
    m_expectedPlsFmt = FORMAT_PLS;
  else
    m_expectedPlsFmt = FORMAT_NONE;

  m_dataMode = HTTP_RESPONSE_HEADER;  // Handle header
  m_streamType = ST_WEBSTREAM;
  m_contentlength = 0;
  m_f_chunked = false;

  x_ps_free(&hostwoext);
  x_ps_free(&extension);
  x_ps_free(&h_host);
  x_ps_free(&rqh);

  return true;
}

bool Audio::parseHttpResponseHeader()
{  // this is the response to a GET / request

  if (m_dataMode != HTTP_RESPONSE_HEADER)
    return false;
  if (!m_lastHost)
  {
    log_e("m_lastHost is NULL");
    return false;
  }

  if (!_http_header_active)
  {
    _http_header_active = true;
    _http_header_line_length = 0;
    _http_content_type_seen = false;
    parse_header_stime = millis();
  }

  char* rhl = _http_header_line;
  uint16_t budget = PLAYLIST_READ_BUDGET;
  if (millis() - parse_header_stime > 4500)
  {
    log_e("timeout");
    m_f_timeout = true;
    goto exit;
  }

  while (budget && _client->available() > 0)
  {
    const int b = _client->read();
    if (b < 0)
      break;
    budget--;
    if (b != '\n')
    {
      if (b < 0x20)
        continue;
      if (_http_header_line_length >= sizeof(_http_header_line) - 1)
      {
        log_e("responseHeaderline overflow");
        goto exit;
      }
      rhl[_http_header_line_length++] = b;
      continue;
    }
    if (!_http_header_line_length)
    {
      if (_http_content_type_seen)
        goto lastToDo;
      goto exit;
    }
    rhl[_http_header_line_length] = '\0';
    _http_header_line_length = 0;

    int16_t posColon = indexOf(rhl, ":", 0);  // lowercase all letters up to the colon
    if (posColon >= 0)
    {
      for (int i = 0; i < posColon; i++)
      {
        rhl[i] = toLowerCase(rhl[i]);
      }
    }
    // log_e("rhl: %s", rhl);
    if (startsWith(rhl, "HTTP/"))
    {  // HTTP status error code
      if (strlen(rhl) < 12)
        goto exit;

      char statusCode[5];
      statusCode[0] = rhl[9];
      statusCode[1] = rhl[10];
      statusCode[2] = rhl[11];
      statusCode[3] = '\0';
      int sc = atoi(statusCode);
      if (sc > 310)
      {  // e.g. HTTP/1.1 301 Moved Permanently
        goto exit;
      }
    }

    else if (startsWith(rhl, "content-type:"))
    {  // content-type: text/html; charset=UTF-8
       //    log_e("cT: %s", rhl);
      int idx = indexOf(rhl + 13, ";");
      if (idx > 0)
        rhl[13 + idx] = '\0';
      if (parseContentType(rhl + 13))
        _http_content_type_seen = true;
      else
      {
        log_e("unknown contentType %s", rhl + 13);
        goto exit;
      }
    }

    else if (startsWith(rhl, "location:"))
    {
      int pos = indexOf(rhl, "http", 0);
      if (pos >= 0)
      {
        const char* c_host = (rhl + pos);
        if (strcmp(c_host, m_lastHost) != 0)
        {  // prevent a loop
          int pos_slash = indexOf(c_host, "/", 9);
          if (pos_slash > 9)
          {
            if (!strncmp(c_host, m_lastHost, pos_slash))
            {
              log_i("redirect to new extension at existing host \"%s\"", c_host);
              if (m_playlistFormat == FORMAT_M3U8)
              {
                x_ps_free(&m_lastHost);
                m_lastHost = x_ps_strdup(c_host);
                m_f_m3u8data = true;
              }
              _http_header_active = false;
              _client->stop();
              return httpPrint(c_host);
            }
          }
          log_i("redirect to new host \"%s\"", c_host);
          m_f_reset_m3u8Codec = false;
          _http_header_active = false;
          return connecttohost(c_host);
        }
      }
    }

    else if (startsWith(rhl, "content-encoding:"))
    {
      log_i("%s", rhl);
      if (indexOf(rhl, "gzip") >= 0)
      {
        log_i("can't extract gzip");
        goto exit;
      }
    }

    else if (startsWith(rhl, "content-disposition:"))
    {
      int pos1, pos2;  // pos3;
      // e.g we have this headerline:  content-disposition: attachment; filename=stream.asx
      // filename is: "stream.asx"
      pos1 = indexOf(rhl, "filename=", 0);
      if (pos1 > 0)
      {
        pos1 += 9;
        if (rhl[pos1] == '\"')
          pos1++;  // remove '\"' around filename if present
        pos2 = strlen(rhl);
        if (rhl[pos2 - 1] == '\"')
          rhl[pos2 - 1] = '\0';
      }
      if (pos1 >= 0)
        log_i("Filename is %s", rhl + pos1);
    }

    else if (startsWith(rhl, "icy-br:"))
    {
      const char* c_bitRate = (rhl + 7);
      int32_t br = atoi(c_bitRate);  // Found bitrate tag, read the bitrate in Kbit
      br = br * 1000;
      setBitrate(br);
      sprintf(m_chbuf, "%lu", (long unsigned int)getBitRate());
    }

    else if (startsWith(rhl, "icy-metaint:"))
    {
      const char* c_metaint = (rhl + 12);
      int32_t i_metaint = atoi(c_metaint);
      m_metaint = i_metaint;
      if (m_metaint)
        m_f_metadata = true;  // Multimediastream
    }

    else if (startsWith(rhl, "icy-name:"))
    {
      char* c_icyname = (rhl + 9);  // Get station name
      trim(c_icyname);
      if (strlen(c_icyname) > 0)
      {
        log_i("icy-name: %s", c_icyname);
      }
    }

    else if (startsWith(rhl, "content-length:"))
    {
      const char* c_cl = (rhl + 15);
      int32_t i_cl = atoi(c_cl);
      m_contentlength = i_cl;
      m_streamType = ST_WEBFILE;  // Stream comes from a fileserver
      log_i("content-length: %lu", (long unsigned int)m_contentlength);
    }

    else if (startsWith(rhl, "icy-description:"))
    {
      latinToUTF8(rhl, sizeof(_http_header_line));  // if already UTF-8 do nothing, otherwise convert to UTF-8
    }

    else if (startsWith(rhl, "transfer-encoding:"))
    {
      if (endsWith(rhl, "chunked") || endsWith(rhl, "Chunked"))
      {  // Station provides chunked transfer
        m_f_chunked = true;
        log_i("chunked data transfer");
      }
    }

    else if (startsWith(rhl, "icy-url:"))
    {
      char* icyurl = (rhl + 8);
      trim(icyurl);
    }

    else if (startsWith(rhl, "www-authenticate:"))
    {
      log_i("authentification failed, wrong credentials?");
      goto exit;
    }
    else
    {
      ;
    }
  }
  if (!_client->connected() && _client->available() == 0)
  {
    log_e("connection closed while reading HTTP header");
    goto exit;
  }
  return false;

exit:  // termination condition
  _http_header_active = false;
  m_dataMode = AUDIO_NONE;
  stopSong();
  return false;

lastToDo:
  _http_header_active = false;
  m_streamType = ST_WEBSTREAM;
  if (m_contentlength > 0)
    m_streamType = ST_WEBFILE;
  if (m_f_chunked)
    m_streamType = ST_WEBFILE;  // Stream comes from a fileserver, metadata have webstreams
  if (m_f_chunked && m_f_metadata)
    m_streamType = ST_WEBSTREAM;

  if (m_codec != CODEC_NONE)
  {
    m_dataMode = AUDIO_DATA;  // Expecting data now
    if (!(m_codec == CODEC_OGG))
    {
      if (!initializeDecoder(m_codec))
        return false;
    }

    log_i("Switch to DATA, metaint is %d", m_metaint);
  }
  else if (m_playlistFormat != FORMAT_NONE)
  {
    vector_clear_and_shrink(m_playlistContent);
    _playlist_bytes_read = 0;
    _playlist_chunk_remaining = 0;
    _playlist_last_activity = millis();
    _playlist_line_length = 0;
    _playlist_trailer_length = 0;
    _playlist_reading_trailers = false;
    _playlist_trailer_cr = false;
    _playlist_trailer_has_data = false;
    _chunk_header_size = 0;
    _chunk_header_length = 0;
    _chunk_header_state = CHUNK_SIZE;
    _chunk_header_has_digits = false;
    _chunk_header_waiting = false;
    m_dataMode = AUDIO_PLAYLISTINIT;  // playlist expected

    log_i("now parse playlist");
  }
  else
  {
    log_i("unknown content found at: %s", m_lastHost);
    goto exit;
  }
  return true;
}

bool Audio::parseContentType(char* ct)
{
  enum : int
  {
    CT_NONE,
    CT_MP3,
    CT_AAC,
    CT_M4A,
    CT_WAV,
    CT_FLAC,
    CT_PLS,
    CT_M3U,
    CT_ASX,
    CT_M3U8,
    CT_TXT,
    CT_OGG = 12
  };

  strlower(ct);
  trim(ct);

  m_codec = CODEC_NONE;
  int ct_val = CT_NONE;

  if (!strcmp(ct, "audio/mpeg"))
    ct_val = CT_MP3;
  else if (!strcmp(ct, "audio/mpeg3"))
    ct_val = CT_MP3;
  else if (!strcmp(ct, "audio/x-mpeg"))
    ct_val = CT_MP3;
  else if (!strcmp(ct, "audio/x-mpeg-3"))
    ct_val = CT_MP3;
  else if (!strcmp(ct, "audio/mp3"))
    ct_val = CT_MP3;
  else if (!strcmp(ct, "audio/aac"))
    ct_val = CT_AAC;
  else if (!strcmp(ct, "audio/x-aac"))
    ct_val = CT_AAC;
  else if (!strcmp(ct, "audio/aacp"))
    ct_val = CT_AAC;
  else if (!strcmp(ct, "video/mp2t"))
  {
    ct_val = CT_AAC;
    if (m_m3u8Codec == CODEC_MP3)
      ct_val = CT_MP3;
  }  // see m3u8redirection()
  else if (!strcmp(ct, "audio/mp4"))
    ct_val = CT_M4A;
  else if (!strcmp(ct, "audio/m4a"))
    ct_val = CT_M4A;
  else if (!strcmp(ct, "audio/x-m4a"))
    ct_val = CT_M4A;
  else if (!strcmp(ct, "audio/wav"))
    ct_val = CT_WAV;
  else if (!strcmp(ct, "audio/x-wav"))
    ct_val = CT_WAV;
  else if (!strcmp(ct, "audio/flac"))
    ct_val = CT_FLAC;
  else if (!strcmp(ct, "audio/x-flac"))
    ct_val = CT_FLAC;
  else if (!strcmp(ct, "audio/scpls"))
    ct_val = CT_PLS;
  else if (!strcmp(ct, "audio/x-scpls"))
    ct_val = CT_PLS;
  else if (!strcmp(ct, "application/pls+xml"))
    ct_val = CT_PLS;
  else if (!strcmp(ct, "audio/mpegurl"))
  {
    ct_val = CT_M3U;
    if (m_expectedPlsFmt == FORMAT_M3U8)
      ct_val = CT_M3U8;
  }
  else if (!strcmp(ct, "audio/x-mpegurl"))
    ct_val = CT_M3U;
  else if (!strcmp(ct, "audio/ms-asf"))
    ct_val = CT_ASX;
  else if (!strcmp(ct, "video/x-ms-asf"))
    ct_val = CT_ASX;
  else if (!strcmp(ct, "audio/x-ms-asx"))
    ct_val = CT_ASX;  // #413
  else if (!strcmp(ct, "application/ogg"))
    ct_val = CT_OGG;
  else if (!strcmp(ct, "audio/ogg"))
    ct_val = CT_OGG;
  else if (!strcmp(ct, "application/vnd.apple.mpegurl"))
    ct_val = CT_M3U8;
  else if (!strcmp(ct, "application/x-mpegurl"))
    ct_val = CT_M3U8;
  else if (!strcmp(ct, "application/octet-stream"))
    ct_val = CT_TXT;  // ??? listen.radionomy.com/1oldies before redirection
  else if (!strcmp(ct, "text/html"))
    ct_val = CT_TXT;
  else if (!strcmp(ct, "text/plain"))
    ct_val = CT_TXT;
  else if (ct_val == CT_NONE)
  {
    log_i("ContentType %s not supported", ct);
    return false;  // nothing valid had been seen
  }
  else
  {
    ;
  }
  switch (ct_val)
  {
    case CT_MP3:
      m_codec = CODEC_MP3;
      log_i("ContentType %s, format is mp3", ct);
      break;
    case CT_AAC:
      m_codec = CODEC_AAC;
      log_i("ContentType %s, format is aac", ct);
      break;
    case CT_M4A:
      m_codec = CODEC_M4A;
      log_i("ContentType %s, format is aac", ct);
      break;
    case CT_FLAC:
      m_codec = CODEC_FLAC;
      log_i("ContentType %s, format is flac", ct);
      break;
    case CT_WAV:
      m_codec = CODEC_WAV;
      log_i("ContentType %s, format is wav", ct);
      break;
    case CT_OGG:
      m_codec = CODEC_OGG;  // determine in first OGG packet -OPUS, VORBIS, FLAC
      m_f_ogg = true;       // maybe flac or opus or vorbis
      break;
    case CT_PLS:
      m_playlistFormat = FORMAT_PLS;
      break;
    case CT_M3U:
      m_playlistFormat = FORMAT_M3U;
      break;
    case CT_ASX:
      m_playlistFormat = FORMAT_ASX;
      break;
    case CT_M3U8:
      m_playlistFormat = FORMAT_M3U8;
      break;
    case CT_TXT:  // overwrite text/plain
      if (m_expectedCodec == CODEC_AAC)
      {
        m_codec = CODEC_AAC;
        log_i("set ct from M3U8 to AAC");
      }
      else if (m_expectedCodec == CODEC_MP3)
      {
        m_codec = CODEC_MP3;
        log_i("set ct from M3U8 to MP3");
      }
      else if (m_expectedCodec == CODEC_FLAC)
      {
        m_codec = CODEC_FLAC;
        log_i("set ct from M3U8 to FLAC");
      }

      if (m_expectedPlsFmt == FORMAT_ASX)
      {
        m_playlistFormat = FORMAT_ASX;
        log_i("set playlist format to ASX");
      }
      else if (m_expectedPlsFmt == FORMAT_M3U)
      {
        m_playlistFormat = FORMAT_M3U;
        log_i("set playlist format to M3U");
      }
      else if (m_expectedPlsFmt == FORMAT_M3U8)
      {
        m_playlistFormat = FORMAT_M3U8;
        log_i("set playlist format to M3U8");
      }
      else if (m_expectedPlsFmt == FORMAT_PLS)
      {
        m_playlistFormat = FORMAT_PLS;
        log_i("set playlist format to PLS");
      }

      break;
    default:
      log_i("%s, unsupported audio format", ct);
      return false;
      break;
  }
  return true;
}

void Audio::processWebStream()
{
  if (m_dataMode != AUDIO_DATA)
    return;  // guard

  const uint16_t maxFrameSize = InBuff.getMaxBlockSize();  // every mp3/aac frame is not bigger

  uint32_t availableBytes = 0;  // available from stream
  bool f_clientIsConnected = _client->connected();

  // first call, set some values to default  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_firstCall)
  {  // runs only ont time per connection, prepare for start
    m_f_firstCall = false;
    m_f_stream = false;
    web_chunkSize = 0;
    m_metacount = m_metaint;
    _chunk_header_size = 0;
    _chunk_header_length = 0;
    _chunk_header_state = CHUNK_SIZE;
    _chunk_header_has_digits = false;
    _chunk_header_waiting = false;
    m_f_allDataReceived = false;
    tmr_lost = millis();
    cnt_lost = 0;
    readMetadata(0, true);  // reset all static vars
  }
  if (f_clientIsConnected)
    availableBytes = _client->available();  // available from stream

  // chunked data tramsfer - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_chunked && !m_f_allDataReceived)
  {
    if (!web_chunkSize)
    {
      if (!readChunkSizeNonBlocking(web_chunkSize))
      {
        if (m_f_running && m_f_stream)
          streamDetection(0);
        return;
      }
      if (!web_chunkSize)
      {
        m_f_allDataReceived = true;
        return;
      }
    }
    availableBytes = min((uint32_t)_client->available(), web_chunkSize);
  }
  else if (m_f_chunked)
    availableBytes = 0;

  // we have metadata  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_metadata && availableBytes)
  {
    if (m_metacount == 0)
    {
      int metaLen = readMetadata(availableBytes);
      if (m_f_chunked)
        web_chunkSize -= metaLen;
      return;
    }
    availableBytes = min(availableBytes, m_metacount);
  }

  // if the buffer is often almost empty issue a warning - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (!m_f_allDataReceived)
  {
    if (streamDetection(availableBytes))
      return;
    if (!f_clientIsConnected)
      m_f_allDataReceived = true;  // connection closed
  }

  // buffer fill routine - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (availableBytes)
  {
    for (uint8_t pass = 0; pass < 2 && availableBytes > 0; ++pass)
    {
      const uint32_t to_read = min(availableBytes, static_cast<uint32_t>(InBuff.writeSpace()));
      if (!to_read)
        break;

      const int32_t bytesAddedToBuffer = _client->read(InBuff.getWritePtr(), to_read);
      if (bytesAddedToBuffer <= 0)
        break;

      if (m_f_metadata)
        m_metacount -= bytesAddedToBuffer;
      if (m_f_chunked)
        web_chunkSize -= bytesAddedToBuffer;
      InBuff.bytesWritten(bytesAddedToBuffer);
      availableBytes -= static_cast<uint32_t>(bytesAddedToBuffer);
      if (static_cast<uint32_t>(bytesAddedToBuffer) < to_read)
        break;
    }
  }

  const size_t buf_size = static_cast<size_t>(InBuff.getBufsize());
  const size_t half_buf = buf_size / 2u;
  const size_t target_prebuffer = max(static_cast<size_t>(maxFrameSize) * 2u, static_cast<size_t>(32768u));
  const size_t prebuffer_bytes = (half_buf > maxFrameSize) ? min(target_prebuffer, half_buf) : (static_cast<size_t>(maxFrameSize) + 1u);

  if (m_f_stream && !m_f_allDataReceived && InBuff.bufferFilled() < maxFrameSize)
  {
    m_f_stream = false;
    log_i("webstream underrun, rebuffering...");
  }

  // start audio decoding - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (!m_f_stream && (InBuff.bufferFilled() >= prebuffer_bytes || (m_f_allDataReceived && InBuff.bufferFilled() > 0)))
  {  // waiting for buffer filled
    if (m_codec == CODEC_OGG)
    {  // log_i("determine correct codec here");
      const size_t available = min(InBuff.bufferFilled(), static_cast<size_t>(maxFrameSize));
      uint8_t codec = determineOggCodec(InBuff.getReadPtr(), available);
      if (codec == CODEC_FLAC)
      {
        if (!initializeDecoder(codec))
          return;
        m_codec = codec;
      }
    }
    log_i("stream ready");
    m_f_stream = true;  // ready to play the audio data
  }

  if (m_f_eof)
  {
    if (m_validSamples)
    {  // something to play before stopSong()
      playChunk();
      return;
    }

    log_i("End of webstream: \"%s\"", m_lastHost);
    stopSong();
  }
}

void Audio::processWebFile()
{
  if (!m_lastHost)
  {
    log_e("m_lastHost is NULL");
    return;
  }  // guard
  const uint32_t maxFrameSize = InBuff.getMaxBlockSize();  // every mp3/aac frame is not bigger
  bool f_clientIsConnected = _client;                      // if _client is Nullptr, we are not connected

  // first call, set some values to default - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_firstCall)
  {  // runs only ont time per connection, prepare for start
    m_f_firstCall = false;
    web_f_waitingForPayload = true;
    m_t0 = millis();
    web_byteCounter = 0;
    web_chunkSize = 0;
    _chunk_header_size = 0;
    _chunk_header_length = 0;
    _chunk_header_state = CHUNK_SIZE;
    _chunk_header_has_digits = false;
    _chunk_header_waiting = false;
    m_f_stream = false;
    m_audioDataSize = m_contentlength;
    m_webFilePos = 0;
    m_controlCounter = 0;
    m_f_allDataReceived = false;
  }

  uint32_t availableBytes = 0;

  if (f_clientIsConnected)
    availableBytes = _client->available();  // available from stream
  else
    log_e("client not connected");
  // waiting for payload - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (web_f_waitingForPayload)
  {
    if (availableBytes == 0)
    {
      if (millis() - m_t0 > 3000)
      {
        web_f_waitingForPayload = false;
        log_e("no payload received, timeout");
        stopSong();
        m_f_running = false;
      }
      return;
    }
    else
    {
      web_f_waitingForPayload = false;
    }
  }

  // chunked data tramsfer - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_chunked && !m_f_allDataReceived)
  {
    if (m_contentlength == web_byteCounter)
    {
      if (!readChunkSizeNonBlocking(web_chunkSize))
      {
        if (m_f_running && m_f_stream)
          streamDetection(0);
        return;
      }
      if (web_chunkSize == 0)
        m_f_allDataReceived = true;  // last chunk
      // log_e("chunk size: %d", chunkSize);
      m_contentlength += web_chunkSize;
      m_audioDataSize += web_chunkSize;
    }
    availableBytes = min((uint32_t)_client->available(), m_contentlength - web_byteCounter);
  }
  else if (m_f_chunked)
    availableBytes = 0;
  if (!m_f_chunked && web_byteCounter >= m_audioDataSize)
  {
    m_f_allDataReceived = true;
  }
  if (!f_clientIsConnected)
  {
    if (!m_f_allDataReceived)
      m_f_allDataReceived = true;
  }  // connection closed
  // log_e("byteCounter %u >= m_audioDataSize %u, m_f_allDataReceived % i", byteCounter, m_contentlength, m_f_allDataReceived);

  // if the buffer is often almost empty issue a warning - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_stream)
  {
    if (streamDetection(availableBytes))
      return;
  }
  availableBytes = min(availableBytes, (uint32_t)InBuff.writeSpace());
  int32_t bytesAddedToBuffer = 0;
  if (f_clientIsConnected)
    bytesAddedToBuffer = _client->read(InBuff.getWritePtr(), availableBytes);
  if (bytesAddedToBuffer > 0)
  {
    m_webFilePos += bytesAddedToBuffer;
    web_byteCounter += bytesAddedToBuffer;
    InBuff.bytesWritten(bytesAddedToBuffer);
  }

  // we have a webfile, read the file header first - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  if (m_controlCounter != 100)
  {
    if (InBuff.bufferFilled() > maxFrameSize || (m_contentlength && (InBuff.bufferFilled() == m_contentlength)))
    {  // at least one complete frame or the file is smaller
      int32_t bytesRead = readAudioHeader(min(InBuff.bufferFilled(), static_cast<size_t>(InBuff.getMaxBlockSize())));
      if (bytesRead > 0)
        InBuff.bytesWasRead(bytesRead);
    }
    return;
  }

  if (m_codec == CODEC_OGG)
  {  // log_i("determine correct codec here");
    const size_t available = min(InBuff.bufferFilled(), static_cast<size_t>(maxFrameSize));
    if (available < OGG_PROBE_LENGTH && !m_f_allDataReceived)
      return;

    uint8_t codec = determineOggCodec(InBuff.getReadPtr(), available);
    if (codec == CODEC_FLAC)
    {
      if (!initializeDecoder(codec))
        return;
      m_codec = codec;
      return;
    }
    else
    {
      stopSong();
      return;
    }
  }

  if (!m_f_stream)
  {
    m_f_stream = true;  // ready to play the audio data
    uint16_t filltime = millis() - m_t0;
    log_i("Webfile: stream ready, buffer filled in %d ms", filltime);
    return;
  }

  // end of webfile reached? - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_eof)
  {  // m_f_eof and m_f_ID3v1TagFound will be set in playAudioData()
    if (m_validSamples)
    {  // something to play before stopSong()
      playChunk();
      return;
    }

    if (m_f_ID3v1TagFound)
      readID3V1Tag();

    stopSong();

    log_i("End of webstream: \"%s\"", m_lastHost);

    return;
  }
  return;
}
// ——————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————————

bool Audio::readChunkSizeNonBlocking(uint32_t& size, uint16_t* budget)
{
  while ((!budget || *budget) && _client->available() > 0)
  {
    const int value = _client->read();
    if (value < 0)
      return false;
    if (budget)
      --*budget;

    if (!_chunk_header_waiting)
    {
      _chunk_header_started_at = millis();
      _chunk_header_waiting = true;
    }

    if (_chunk_header_state == CHUNK_DATA_CR)
    {
      if (value != '\r')
        goto invalid;
      _chunk_header_state = CHUNK_DATA_LF;
      continue;
    }
    if (_chunk_header_state == CHUNK_DATA_LF)
    {
      if (value != '\n')
        goto invalid;
      _chunk_header_state = CHUNK_SIZE;
      continue;
    }

    if (++_chunk_header_length > CHUNK_HEADER_MAX_LENGTH)
      goto invalid;

    if (_chunk_header_state == CHUNK_SIZE_LF)
    {
      if (value != '\n')
        goto invalid;
      size = _chunk_header_size;
      _chunk_header_size = 0;
      _chunk_header_length = 0;
      _chunk_header_has_digits = false;
      _chunk_header_waiting = false;
      _chunk_header_state = size ? CHUNK_DATA_CR : CHUNK_SIZE;
      return true;
    }

    if (value == '\r')
    {
      if (!_chunk_header_has_digits)
        goto invalid;
      _chunk_header_state = CHUNK_SIZE_LF;
      continue;
    }

    if (_chunk_header_state == CHUNK_EXTENSION)
    {
      if (value < 0x20 && value != '\t')
        goto invalid;
      continue;
    }

    uint32_t digit;
    if (value >= '0' && value <= '9')
      digit = value - '0';
    else if (value >= 'a' && value <= 'f')
      digit = value - 'a' + 10;
    else if (value >= 'A' && value <= 'F')
      digit = value - 'A' + 10;
    else if (_chunk_header_has_digits && (value == ';' || value == ' ' || value == '\t'))
    {
      _chunk_header_state = CHUNK_EXTENSION;
      continue;
    }
    else
      goto invalid;

    if (_chunk_header_size > (UINT32_MAX - digit) / 16)
      goto invalid;
    _chunk_header_size = _chunk_header_size * 16 + digit;
    _chunk_header_has_digits = true;
  }

  if (!_client->connected() && _client->available() == 0)
  {
    log_e("connection lost while reading chunk header");
    stopSong();
  }
  else if (_chunk_header_waiting && millis() - _chunk_header_started_at > CHUNK_HEADER_TIMEOUT_MS)
  {
    log_e("chunkedDataTransfer: timeout");
    stopSong();
  }
  return false;

invalid:
  log_e("invalid chunk header");
  stopSong();
  return false;
}

uint16_t Audio::readMetadata(uint16_t maxBytes, bool first)
{
  uint16_t res = 0;
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (first)
  {
    meta_pos_ml = 0;
    meta_metalen = 0;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (!maxBytes)
    return 0;  // guard

  if (!meta_metalen)
  {
    int b = _client->read();  // First byte of metadata?
    if (b < 0)
    {
      log_i("client->read() failed (%d)", b);
      return 0;
    }
    meta_metalen = b * 16;  // New count for metadata including length byte, max 4096
    meta_pos_ml = 0;
    m_chbuf[meta_pos_ml] = 0;  // Prepare for new line
    res = 1;
    maxBytes--;
  }
  if (!meta_metalen)
  {
    m_metacount = m_metaint;
    return res;
  }  // metalen is 0
  if (meta_metalen < m_chbufSize)
  {
    const uint16_t to_read = min(min((uint16_t)(meta_metalen - meta_pos_ml), maxBytes),
                                 (uint16_t)min(_client->available(), (int)UINT16_MAX));
    if (to_read)
    {
      const int read = _client->read((uint8_t*)&m_chbuf[meta_pos_ml], to_read);
      if (read > 0)
      {
        res += read;
        meta_pos_ml += read;
      }
    }
  }
  else
  {  // metadata doesn't fit in m_chbuf
    uint8_t c = 0;
    while (meta_pos_ml != meta_metalen && maxBytes && _client->available())
    {
      const int read = _client->read(&c, 1);
      if (read > 0)
      {
        meta_pos_ml++;
        res++;
        maxBytes--;
      }
      else
      {
        return res;
      }
    }
    if (meta_pos_ml == meta_metalen)
    {
      m_metacount = m_metaint;
      meta_metalen = 0;
      meta_pos_ml = 0;
    }
    return res;
  }
  if (meta_pos_ml == meta_metalen)
  {
    m_chbuf[meta_pos_ml] = '\0';
    if (strlen(m_chbuf))
    {  // Any info present?
      // metaline contains artist and song name.  For example:
      // "StreamTitle='Don McLean - American Pie';StreamUrl='';"
      // Sometimes it is just other info like:
      // "StreamTitle='60s 03 05 Magic60s';StreamUrl='';"
      // Isolate the StreamTitle, remove leading and trailing quotes if present.
      latinToUTF8(m_chbuf, m_chbufSize);           // convert to UTF-8 if necessary
      int pos = indexOf(m_chbuf, "song_spot", 0);  // remove some irrelevant infos
      if (pos > 3)
      {  // e.g. song_spot="T" MediaBaseId="0" itunesTrackId="0"
        m_chbuf[pos] = 0;
      }
      showstreamtitle(m_chbuf);  // Show artist and title if present in metadata
    }
    m_metacount = m_metaint;
    meta_metalen = 0;
    meta_pos_ml = 0;
  }
  return res;
}

void Audio::showstreamtitle(char* ml)
{
  // example for ml:
  // StreamTitle='Oliver Frank - Mega Hitmix';StreamUrl='www.radio-welle-woerthersee.at';
  // or adw_ad='true';durationMilliseconds='10135';adId='34254';insertionType='preroll';
  // html: 'Bielszy odcie&#324; bluesa 682 cz.1' --> 'Bielszy odcień bluesa 682 cz.1'

  if (!ml)
    return;

  htmlToUTF8(ml);  // convert to UTF-8

  int16_t idx1, idx2, idx4, idx5, idx6, idx7, titleLen = 0, artistLen = 0;
  uint16_t hash = 0;

  idx1 = indexOf(ml, "StreamTitle=", 0);  // Streamtitle found
  if (idx1 < 0)
    idx1 = indexOf(ml, "Title:", 0);  // Title found (e.g. https://stream-hls.bauermedia.pt/comercial.aac/playlist.m3u8)

  if (idx1 >= 0)
  {
    if (indexOf(ml, "xml version=", 7) > 0)
    {
      /* e.g. xmlStreamTitle
            StreamTitle='<?xml version="1.0" encoding="utf-8"?><RadioInfo><Table><DB_ALBUM_ID>37364</DB_ALBUM_ID>
            <DB_ALBUM_IMAGE>00000037364.jpg</DB_ALBUM_IMAGE><DB_ALBUM_NAME>Boyfriend</DB_ALBUM_NAME>
            <DB_ALBUM_TYPE>Single</DB_ALBUM_TYPE><DB_DALET_ARTIST_NAME>DOVE CAMERON</DB_DALET_ARTIST_NAME>
            <DB_DALET_ITEM_CODE>CD4161</DB_DALET_ITEM_CODE><DB_DALET_TITLE_NAME>BOYFRIEND</DB_DALET_TITLE_NAME>
            <DB_FK_SITE_ID>2</DB_FK_SITE_ID><DB_IS_MUSIC>1</DB_IS_MUSIC><DB_LEAD_ARTIST_ID>26303</DB_LEAD_ARTIST_ID>
            <DB_LEAD_ARTIST_NAME>Dove Cameron</DB_LEAD_ARTIST_NAME><DB_RADIO_IMAGE>cidadefm.jpg</DB_RADIO_IMAGE>
            <DB_RADIO_NAME>Cidade</DB_RADIO_NAME><DB_SONG_ID>120126</DB_SONG_ID><DB_SONG_LYRIC>60981</DB_SONG_LYRIC>
            <DB_SONG_NAME>Boyfriend</DB_SONG_NAME></Table><AnimadorInfo><TITLE>Cidade</TITLE>
            <START_TIME_UTC>2022-11-15T22:00:00+00:00</START_TIME_UTC><END_TIME_UTC>2022-11-16T06:59:59+00:00
            </END_TIME_UTC><SHOW_NAME>Cidade</SHOW_NAME><SHOW_HOURS>22h às 07h</SHOW_HOURS><SHOW_PANEL>0</SHOW_PANEL>
            </AnimadorInfo></RadioInfo>';StreamUrl='';
      */

      idx4 = indexOf(ml, "<DB_DALET_TITLE_NAME>");
      idx5 = indexOf(ml, "</DB_DALET_TITLE_NAME>");

      idx6 = indexOf(ml, "<DB_LEAD_ARTIST_NAME>");
      idx7 = indexOf(ml, "</DB_LEAD_ARTIST_NAME>");

      if (idx4 == -1 || idx5 < idx4 + 21)
        return;
      idx4 += 21;  // <DB_DALET_TITLE_NAME>
      titleLen = idx5 - idx4;

      if (idx6 != -1 && idx7 >= idx6 + 21)
      {
        idx6 += 21;  // <DB_LEAD_ARTIST_NAME>
        artistLen = idx7 - idx6;
      }

      char* title = NULL;
      title = (char*)malloc(titleLen + artistLen + 4);
      if (!title)
        return;

      memcpy(title, ml + idx4, titleLen);
      title[titleLen] = '\0';

      if (artistLen)
      {
        memcpy(title + titleLen, " - ", 3);
        memcpy(title + titleLen + 3, ml + idx6, artistLen);
        title[titleLen + 3 + artistLen] = '\0';
      }

      const size_t full_len = strlen(title);
      for (size_t idx = 0; idx < full_len; ++idx)
        hash += title[idx] * idx + 1;
      if (m_streamTitleHash != hash)
        m_streamTitleHash = hash;

      _stream_title = title;
      _is_stream_title_updated = true;

      x_ps_free(&title);
      return;
    }

    idx2 = indexOf(ml, ";", idx1);
    char* sTit;
    if (idx2 >= 0)
      sTit = strndup(ml + idx1, idx2 - idx1);
    else
      sTit = strdup(ml + idx1);

    if (!sTit)
      return;

    const size_t title_length = strlen(sTit);
    for (size_t idx = 0; idx < title_length; ++idx)
      hash += sTit[idx] * idx + 1;

    if (m_streamTitleHash != hash)
    {
      m_streamTitleHash = hash;
      log_i("%.*s", m_ibuffSize, sTit);

      uint8_t pos = startsWith(sTit, "StreamTitle=") ? 12 : 6;
      if (sTit[pos] == '\'')
        pos++;  // remove leading  \'
      if (title_length > pos && sTit[title_length - 1] == '\'')
        sTit[title_length - 1] = '\0';  // remove trailing \'

      _stream_title = sTit + pos;
      _is_stream_title_updated = true;
    }
    x_ps_free(&sTit);
  }

  idx1 = indexOf(ml, "StreamUrl=", 0);
  idx2 = indexOf(ml, ";", idx1);
  if (idx1 >= 0 && idx2 > idx1)
  {  // StreamURL found
    uint16_t len = idx2 - idx1;
    char* sUrl;
    sUrl = strndup(ml + idx1, len + 1);
    if (!sUrl)
      return;

    sUrl[len] = '\0';

    hash = 0;
    for (uint16_t idx = 0; idx < len; ++idx)
      hash += sUrl[idx] * idx + 1;
    if (m_streamTitleHash != hash)
    {
      m_streamTitleHash = hash;
      log_i("%.*s", m_ibuffSize, sUrl);
    }
    x_ps_free(&sUrl);
  }

  idx1 = indexOf(ml, "adw_ad=", 0);
  if (idx1 >= 0)
  {  // Advertisement found
    idx1 = indexOf(ml, "durationMilliseconds=", 0);
    idx2 = indexOf(ml, ";", idx1);
    if (idx1 >= 0 && idx2 > idx1)
    {
      uint16_t len = idx2 - idx1;
      char* sAdv;
      sAdv = strndup(ml + idx1, len + 1);
      if (!sAdv)
        return;

      sAdv[len] = '\0';
      log_i("%s", sAdv);
      x_ps_free(&sAdv);
    }
  }
}
