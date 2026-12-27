#include "Audio.h"

#include "util/string_util.h"

using namespace pixeler;

static constexpr uint16_t CHUNK_HEADER_MAX_LENGTH = 1024;
static constexpr uint32_t CHUNK_HEADER_TIMEOUT_MS = 2000;
static constexpr uint32_t PLAYLIST_TIMEOUT_MS = 2000;
static constexpr uint16_t PLAYLIST_READ_BUDGET = 1024;
static const char* const HLS_CODEC_NAMES[] = {
    "mp4a.40.34", "mp4a.40.01", "mp4a.40.2", "mp4a.40.02", "mp4a.40.29",
    "mp4a.40.42", "mp4a.40.5", "mp4a.40.05", "mp4a.67"};

enum : uint8_t
{
  CHUNK_SIZE = 0
};

bool Audio::readPlayListData()
{
  if (m_dataMode != AUDIO_PLAYLISTINIT)
    return false;

  uint16_t budget = PLAYLIST_READ_BUDGET;
  bool complete = false;
  while (budget && _client->available() > 0)
  {
    if (m_f_chunked && !_playlist_reading_trailers && !_playlist_chunk_remaining)
    {
      const uint16_t previous_budget = budget;
      if (!readChunkSizeNonBlocking(_playlist_chunk_remaining, &budget))
      {
        if (!m_f_running)
          return false;
        if (budget < previous_budget)
          _playlist_last_activity = millis();
        break;
      }
      _playlist_last_activity = millis();
      if (!_playlist_chunk_remaining)
        _playlist_reading_trailers = true;
      continue;
    }

    const int value = _client->read();
    if (value < 0)
      break;
    budget--;
    _playlist_last_activity = millis();

    if (_playlist_reading_trailers)
    {
      if (++_playlist_trailer_length > CHUNK_HEADER_MAX_LENGTH)
      {
        log_e("playlist trailers too long");
        goto error;
      }
      if (_playlist_trailer_cr)
      {
        if (value != '\n')
        {
          log_e("invalid playlist trailer");
          goto error;
        }
        _playlist_trailer_cr = false;
        if (!_playlist_trailer_has_data)
        {
          complete = true;
          break;
        }
        _playlist_trailer_has_data = false;
      }
      else if (value == '\r')
        _playlist_trailer_cr = true;
      else if (value == '\n')
      {
        log_e("invalid playlist trailer");
        goto error;
      }
      else
        _playlist_trailer_has_data = true;
      continue;
    }

    _playlist_bytes_read++;
    if (m_f_chunked)
      _playlist_chunk_remaining--;

    if (value == '\n')
    {
      if (!appendPlaylistLine())
        goto error;
    }
    else if (value != '\r')
    {
      if (_playlist_line_length >= sizeof(_playlist_line) - 1)
      {
        log_e("playlist line too long");
        goto error;
      }
      _playlist_line[_playlist_line_length++] = value;
    }

    if (!m_f_chunked && m_contentlength && _playlist_bytes_read == m_contentlength)
    {
      complete = true;
      break;
    }
  }

  if (!complete && !_client->connected() && _client->available() == 0)
  {
    if (m_f_chunked || (m_contentlength && _playlist_bytes_read < m_contentlength))
    {
      log_e("playlist connection closed before completion");
      goto error;
    }
    complete = true;
  }

  if (!complete)
  {
    if (millis() - _playlist_last_activity > PLAYLIST_TIMEOUT_MS)
    {
      log_e("playlist timeout");
      goto error;
    }
    return true;
  }

  if (!appendPlaylistLine())
    goto error;
  m_dataMode = AUDIO_PLAYLISTDATA;
  return true;

error:
  vector_clear_and_shrink(m_playlistContent);
  stopSong();
  return false;
}


bool Audio::appendPlaylistLine()
{
  if (!_playlist_line_length)
    return true;
  _playlist_line[_playlist_line_length] = '\0';
  _playlist_line_length = 0;
  if (startsWith(_playlist_line, "<!DOCTYPE") || startsWith(_playlist_line, "<html"))
  {
    log_i("url is a webpage!");
    return false;
  }
  if (!m_f_psramFound && m_playlistContent.size() >= 100)
  {
    log_e("playlist exceeds 100 lines without PSRAM");
    return false;
  }
  char* line = x_ps_strdup(_playlist_line);
  if (!line)
    return false;
  m_playlistContent.push_back(line);
  return true;
}


const char* Audio::parsePlaylist_M3U()
{
  const size_t lines = m_playlistContent.size();
  int pos = 0;
  char* host = nullptr;

  for (size_t i = 0; i < lines; i++)
  {
    if (indexOf(m_playlistContent[i], "#EXTINF:") >= 0)
    {  // Info?
      continue;
    }
    if (startsWith(m_playlistContent[i], "#"))
    {  // Commentline?
      continue;
    }

    pos = indexOf(m_playlistContent[i], "http://:@", 0);  // ":@"??  remove that!
    if (pos >= 0)
    {
      log_i("Entry in playlist found: %s", (m_playlistContent[i] + pos + 9));
      host = m_playlistContent[i] + pos + 9;
      break;
    }
    // log_i("Entry in playlist found: %s", pl);
    pos = indexOf(m_playlistContent[i], "http", 0);  // Search for "http"
    if (pos >= 0)
    {                                     // Does URL contain "http://"?
                                          //    log_e("%s pos=%i", m_playlistContent[i], pos);
      host = m_playlistContent[i] + pos;  // Yes, set new host
      break;
    }
  }
  //    vector_clear_and_shrink(m_playlistContent);
  return host;
}


const char* Audio::parsePlaylist_PLS()
{
  const size_t lines = m_playlistContent.size();
  int pos = 0;
  char* host = nullptr;

  for (size_t i = 0; i < lines; i++)
  {
    if (i == 0)
    {
      if (strlen(m_playlistContent[0]) == 0)
        goto exit;  // empty line
      if (strcmp(m_playlistContent[0], "[playlist]") != 0)
      {                                     // first entry in valid pls
        m_dataMode = HTTP_RESPONSE_HEADER;  // pls is not valid
        log_i("pls is not valid, switch to HTTP_RESPONSE_HEADER");
        goto exit;
      }
      continue;
    }
    if (startsWith(m_playlistContent[i], "File1"))
    {
      if (host)
        continue;                                      // we have already a url
      pos = indexOf(m_playlistContent[i], "http", 0);  // File1=http://streamplus30.leonex.de:14840/;
      if (pos >= 0)
      {                                     // yes, URL contains "http"?
        host = m_playlistContent[i] + pos;  // Now we have an URL for a stream in host.
      }
      continue;
    }
    if (startsWith(m_playlistContent[i], "Title1"))
    {  // Title1=Antenne Tirol
      const char* plsStationName = (m_playlistContent[i] + 7);
      log_i("StationName: \"%s\"", plsStationName);
      continue;
    }
    if (startsWith(m_playlistContent[i], "Length1"))
    {
      continue;
    }
    if (indexOf(m_playlistContent[i], "Invalid username") >= 0)
    {             // Unable to access account:
      goto exit;  // Invalid username or password
    }
  }
  return host;

exit:
  stopSong();
  vector_clear_and_shrink(m_playlistContent);
  m_dataMode = AUDIO_NONE;
  return nullptr;
}


const char* Audio::parsePlaylist_ASX()
{  // Advanced Stream Redirector
  const size_t lines = m_playlistContent.size();
  bool f_entry = false;
  int pos = 0;
  char* host = nullptr;

  for (size_t i = 0; i < lines; i++)
  {
    int p1 = indexOf(m_playlistContent[i], "<", 0);
    int p2 = indexOf(m_playlistContent[i], ">", 1);
    if (p1 >= 0 && p2 > p1)
    {  // #196 set all between "< ...> to lowercase
      for (int j = p1; j < p2; j++)
      {
        m_playlistContent[i][j] = toLowerCase(m_playlistContent[i][j]);
      }
    }
    if (indexOf(m_playlistContent[i], "<entry>") >= 0)
      f_entry = true;  // found entry tag (returns -1 if not found)
    if (f_entry)
    {
      if (indexOf(m_playlistContent[i], "ref href") > 0)
      {  //  <ref href="http://87.98.217.63:24112/stream" />
        pos = indexOf(m_playlistContent[i], "http", 0);
        if (pos > 0)
        {
          host = (m_playlistContent[i] + pos);  // http://87.98.217.63:24112/stream" />
          int pos1 = indexOf(host, "\"", 0);    // http://87.98.217.63:24112/stream
          if (pos1 > 0)
            host[pos1] = '\0';  // Now we have an URL for a stream in host.
        }
      }
    }
    pos = indexOf(m_playlistContent[i], "<title>", 0);
    if (pos >= 0)
    {
      char* plsStationName = (m_playlistContent[i] + pos + 7);  // remove <Title>
      pos = indexOf(plsStationName, "</", 0);
      if (pos >= 0)
        *(plsStationName + pos) = 0;  // remove </Title>

      log_i("StationName: \"%s\"", plsStationName);
    }

    if (indexOf(m_playlistContent[i], "http") == 0 && !f_entry)
    {  // url only in asx
      host = m_playlistContent[i];
    }
  }
  return host;
}


const char* Audio::parsePlaylist_M3U8()
{
  // example: audio chunks
  // #EXTM3U
  // #EXT-X-TARGETDURATION:10
  // #EXT-X-MEDIA-SEQUENCE:163374040
  // #EXT-X-DISCONTINUITY
  // #EXTINF:10,title="text=\"Spot Block End\" amgTrackId=\"9876543\"",artist=" ",url="length=\"00:00:00\""
  // http://n3fa-e2.revma.ihrhls.com/zc7729/63_sdtszizjcjbz02/main/163374038.aac
  // #EXTINF:10,title="text=\"Spot Block End\" amgTrackId=\"9876543\"",artist=" ",url="length=\"00:00:00\""
  // http://n3fa-e2.revma.ihrhls.com/zc7729/63_sdtszizjcjbz02/main/163374039.aac

  if (!m_lastHost)
  {
    log_e("m_lastHost is NULL");
    return NULL;
  }  // guard

  bool f_EXTINF_found = false;
  char llasc[21];  // uint64_t max = 18,446,744,073,709,551,615  thats 20 chars + \0
  if (m_f_firstM3U8call)
  {
    m_f_firstM3U8call = false;
    xMedSeq = 0;
    f_mediaSeq_found = false;
    _media_seq_checked = false;
  }

  const size_t lines = m_playlistContent.size();
  bool f_begin = false;
  char* ret;
  if (lines)
  {
    for (size_t i = 0; i < lines; i++)
    {
      if (strlen(m_playlistContent[i]) == 0)
        continue;  // empty line
      if (startsWith(m_playlistContent[i], "#EXTM3U"))
      {
        f_begin = true;
        continue;
      }  // what we expected
      if (!f_begin)
        continue;

      if (startsWith(m_playlistContent[i], "#EXT-X-STREAM-INF:"))
      {
        uint8_t codec = CODEC_NONE;
        ret = m3u8redirection(&codec);
        if (ret)
        {
          m_m3u8Codec = codec;  // can be AAC or MP3
          x_ps_free(&m_lastM3U8host);
          m_lastM3U8host = ret;
          vector_clear_and_shrink(m_playlistContent);
          return NULL;
        }
      }
      if (m_codec == CODEC_NONE)
      {
        m_codec = CODEC_AAC;
        if (m_m3u8Codec == CODEC_MP3)
          m_codec = CODEC_MP3;
      }  // if we have no redirection

      // "#EXT-X-DISCONTINUITY-SEQUENCE: // not used, 0: seek for continuity numbers, is sometimes not set
      // "#EXT-X-MEDIA-SEQUENCE:"        // not used, is unreliable
      if (startsWith(m_playlistContent[i], "#EXT-X-VERSION:"))
        continue;
      if (startsWith(m_playlistContent[i], "#EXT-X-ALLOW-CACHE:"))
        continue;
      if (startsWith(m_playlistContent[i], "##"))
        continue;
      if (startsWith(m_playlistContent[i], "#EXT-X-INDEPENDENT-SEGMENTS"))
        continue;
      if (startsWith(m_playlistContent[i], "#EXT-X-PROGRAM-DATE-TIME:"))
        continue;

      if (!_media_seq_checked && startsWith(m_playlistContent[i], "#EXTINF"))
      {
        _media_seq_checked = true;
        xMedSeq = m3u8_findMediaSeqInURL();
        if (xMedSeq != UINT64_MAX)
          f_mediaSeq_found = true;
      }

      if (startsWith(m_playlistContent[i], "#EXTINF"))
      {
        f_EXTINF_found = true;
        if (STfromEXTINF(m_playlistContent[i]))
        {
          showstreamtitle(m_chbuf);
        }
        i++;
        if (i >= lines)
          break;
        if (startsWith(m_playlistContent[i], "#"))
          i++;  // #MY-USER-CHUNK-DATA-1:ON-TEXT-DATA="20....
        if (i >= lines)
          break;

        char* tmp = nullptr;
        if (!startsWith(m_playlistContent[i], "http"))
        {
          //  playlist:   http://station.com/aaa/bbb/xxx.m3u8
          //  chunklist:  http://station.com/aaa/bbb/ddd.aac
          //  result:     http://station.com/aaa/bbb/ddd.aac

          const char* base = m_lastM3U8host ? m_lastM3U8host : m_lastHost;
          if (!base)
            continue;

          tmp = x_ps_calloc(strlen(base) + strlen(m_playlistContent[i]) + 2, sizeof(char));
          if (!tmp)
            continue;

          strcpy(tmp, base);

          if (m_playlistContent[i][0] != '/')
          {
            //  playlist:   http://station.com/aaa/bbb/xxx.m3u8  // tmp
            //  chunklist:  ddd.aac                              // m_playlistContent[i]
            //  result:     http://station.com/aaa/bbb/ddd.aac   // m_playlistContent[i]

            const int path_start = indexOf(tmp, "/", 8);
            if (path_start < 0)
              strcat(tmp, "/");
            else
              tmp[lastIndexOf(tmp, "/") + 1] = '\0';
            strcat(tmp, m_playlistContent[i]);
          }
          else
          {
            //  playlist:   http://station.com/aaa/bbb/xxx.m3u8
            //  chunklist:  /aaa/bbb/ddd.aac
            //  result:     http://station.com/aaa/bbb/ddd.aac

            int idx = indexOf(tmp, "/", 8);
            if (idx >= 0)
              tmp[idx] = '\0';
            strcat(tmp, m_playlistContent[i]);
          }
        }
        else
        {
          tmp = strdup(m_playlistContent[i]);
        }
        if (!tmp)
          continue;

        if (f_mediaSeq_found)
        {
          lltoa(xMedSeq, llasc, 10);
          if (indexOf(tmp, llasc) > 0)
          {
            m_playlistURL.insert(m_playlistURL.begin(), tmp);
            tmp = nullptr;
            xMedSeq++;
          }
          else
          {
            lltoa(xMedSeq + 1, llasc, 10);
            if (indexOf(tmp, llasc) > 0)
            {
              m_playlistURL.insert(m_playlistURL.begin(), tmp);
              tmp = nullptr;
              log_e("mediaseq %llu skipped", xMedSeq);
              xMedSeq += 2;
            }
          }
        }
        else
        {  // without mediaSeqNr, with hash
          uint32_t hash = simpleHash(tmp);
          if (m_hashQueue.size() == 0)
          {
            m_hashQueue.insert(m_hashQueue.begin(), hash);
            m_playlistURL.insert(m_playlistURL.begin(), tmp);
            tmp = nullptr;
          }
          else
          {
            bool known = false;
            for (int i = 0; i < m_hashQueue.size(); i++)
            {
              if (hash == m_hashQueue[i])
              {
                log_i("file already known %s", tmp);
                known = true;
              }
            }
            if (!known)
            {
              m_hashQueue.insert(m_hashQueue.begin(), hash);
              m_playlistURL.insert(m_playlistURL.begin(), tmp);
              tmp = nullptr;
            }
          }
          if (m_hashQueue.size() > 20)
            m_hashQueue.pop_back();
        }

        x_ps_free(&tmp);

        continue;
      }
    }
    vector_clear_and_shrink(m_playlistContent);  // clear after reading everything, m_playlistContent.size is now 0
  }

  if (m_playlistURL.size() > 0)
  {
    x_ps_free(&m_playlistBuff);

    if (m_playlistURL[m_playlistURL.size() - 1])
    {
      m_playlistBuff = m_playlistURL[m_playlistURL.size() - 1];
      m_playlistURL.pop_back();
      m_playlistURL.shrink_to_fit();
    }
    if (!m_playlistBuff)
      return NULL;

    log_i("now playing %s", m_playlistBuff);
    if (endsWith(m_playlistBuff, "ts"))
      m_f_ts = true;
    if (indexOf(m_playlistBuff, ".ts?") > 0)
      m_f_ts = true;
    return m_playlistBuff;
  }
  else
  {
    if (f_EXTINF_found)
    {
      if (f_mediaSeq_found)
      {
        if (m_playlistContent.size() == 0)
          return NULL;
        uint64_t mediaSeq = m3u8_findMediaSeqInURL();
        if (xMedSeq == 0 || xMedSeq == UINT64_MAX)
        {
          log_e("xMediaSequence not found");
          connecttohost(m_lastHost);
        }
        if (mediaSeq < xMedSeq)
        {
          uint64_t diff = xMedSeq - mediaSeq;
          if (diff < 10)
          {
            ;
          }
          else
          {
            if (m_playlistContent.size() > 0)
            {
              for (int j = 0; j < lines; j++)
              {
                log_i("lines %i, %s", lines, m_playlistContent[j]);
              }
            }
            else
            {
              ;
            }

            if (m_playlistURL.size() > 0)
            {
              for (int j = 0; j < m_playlistURL.size(); j++)
              {
                log_i("m_playlistURL lines %i, %s", j, m_playlistURL[j]);
              }
            }
            else
            {
              ;
            }

            if (m_playlistURL.size() == 0)
            {
              m_f_reset_m3u8Codec = false;
              connecttohost(m_lastHost);
            }
          }
        }
        else
        {
          if (mediaSeq != UINT64_MAX)
          {
            log_e("err, %u packets lost from %u, to %u", mediaSeq - xMedSeq, xMedSeq, mediaSeq);
          }
          xMedSeq = mediaSeq;
        }
      }  // f_medSeq_found
    }
  }
  return NULL;
}


char* Audio::m3u8redirection(uint8_t* codec)
{
  if (!m_lastHost)
  {
    log_e("m_lastHost is NULL");
    return NULL;
  }  // guard
  size_t choosenLine = 0;
  const size_t plcSize = m_playlistContent.size();
  int8_t cS = 100;

  for (size_t i = 0; i < plcSize; i++)
  {  // looking for lowest codeString
    int16_t posCodec = indexOf(m_playlistContent[i], "CODECS=\"mp4a");
    if (posCodec > 0)
    {
      bool found = false;
      for (uint8_t j = 0; j < sizeof(HLS_CODEC_NAMES) / sizeof(HLS_CODEC_NAMES[0]); j++)
      {
        if (indexOf(m_playlistContent[i], HLS_CODEC_NAMES[j]) > 0)
        {
          if (j < cS)
          {
            cS = j;
            choosenLine = i;
          }
          found = true;
        }
      }
      if (!found)
        log_e("codeString %s not in list", m_playlistContent[i] + posCodec);
    }
    if (cS == 0)
      *codec = CODEC_MP3;
    if (cS > 0 && cS < 100)
      *codec = CODEC_AAC;
  }

  char* tmp = nullptr;
  choosenLine++;  // next line is the redirection url

  if (cS == 100)
  {                      // "mp4a.xx.xx" not found
    *codec = CODEC_AAC;  // assume AAC
    for (size_t i = 0; i < plcSize; i++)
    {  // we have no codeString, looking for "http"
      if (startsWith(m_playlistContent[i], "http"))
        choosenLine = i;
    }
  }

  if (choosenLine >= plcSize || !m_playlistContent[choosenLine])
  {
    log_e("m3u8 redirection URL not found");
    return NULL;
  }

  if (!startsWith(m_playlistContent[choosenLine], "http"))
  {
    // http://livees.com/prog_index.m3u8 and prog_index48347.aac -->
    // http://livees.com/prog_index48347.aac http://livees.com/prog_index.m3u8 and chunklist022.m3u8 -->
    // http://livees.com/chunklist022.m3u8

    tmp = (char*)malloc(strlen(m_lastHost) + strlen(m_playlistContent[choosenLine]) + 1);
    if (!tmp)
      return NULL;
    strcpy(tmp, m_lastHost);
    int idx1 = lastIndexOf(tmp, "/");
    strcpy(tmp + idx1 + 1, m_playlistContent[choosenLine]);
  }
  else
  {
    tmp = strdup(m_playlistContent[choosenLine]);
  }

  if (startsWith(m_playlistContent[choosenLine], "../"))
  {
    // ../../2093120-b/RISMI/stream01/streamPlaylist.m3u8
    x_ps_free(&tmp);
    tmp = (char*)malloc(strlen(m_lastHost) + strlen(m_playlistContent[choosenLine]) + 2);
    if (!tmp)
      return NULL;
    strcpy(tmp, m_lastHost);
    const int path_start = indexOf(tmp, "/", 8);
    int idx1 = lastIndexOf(tmp, "/");
    if (path_start < 0 || idx1 < path_start)
    {
      free(tmp);
      return NULL;
    }
    tmp[idx1] = '\0';

    while (startsWith(m_playlistContent[choosenLine], "../"))
    {
      memmove(m_playlistContent[choosenLine], m_playlistContent[choosenLine] + 3, strlen(m_playlistContent[choosenLine] + 3) + 1);  // shift << 3
      idx1 = lastIndexOf(tmp, "/");
      if (idx1 < path_start)
      {
        free(tmp);
        return NULL;
      }
      tmp[idx1] = '\0';
    }
    strcat(tmp, "/");
    strcat(tmp, m_playlistContent[choosenLine]);
  }

  if (!tmp)
    return nullptr;

  x_ps_free(&m_playlistContent[choosenLine]);

  return tmp;  // it's a redirection, a new m3u8 playlist
}


uint64_t Audio::m3u8_findMediaSeqInURL()
{
  std::vector<char*> m_linesWithSeqNr;
  bool addNextLine = false;
  int idx = -1;
  for (size_t i = 0; i < m_playlistContent.size(); i++)
  {
    //  log_e("pl%i = %s", i, m_playlistContent[i]);
    if (!startsWith(m_playlistContent[i], "#EXTINF:") && addNextLine)
    {
      char* line = x_ps_realloc(m_linesWithSeqNr[idx], strlen(m_linesWithSeqNr[idx]) + strlen(m_playlistContent[i]) + 1);
      if (!line)
      {
        log_e("realloc failed");
        vector_clear_and_shrink(m_linesWithSeqNr);
        return UINT64_MAX;
      }
      m_linesWithSeqNr[idx] = line;
      strcat(m_linesWithSeqNr[idx], m_playlistContent[i]);
    }
    if (startsWith(m_playlistContent[i], "#EXTINF:"))
    {
      idx++;
      char* line = x_ps_strdup(m_playlistContent[i]);
      if (!line)
      {
        vector_clear_and_shrink(m_linesWithSeqNr);
        return UINT64_MAX;
      }
      m_linesWithSeqNr.push_back(line);
      addNextLine = true;
    }
  }

  // for (uint16_t i = 0; i < m_linesWithSeqNr.size(); i++) {
  //     log_e("m_linesWithSeqNr[%i] = %s", i, m_linesWithSeqNr[i]);
  // }

  if (m_linesWithSeqNr.size() < 3)
  {
    log_e("not enough lines with \"#EXTINF:\" found");
    vector_clear_and_shrink(m_linesWithSeqNr);
    return UINT64_MAX;
  }

  // Look for differences from right:                                                    ∨
  // http://lampsifmlive.mdc.akamaized.net/strmLampsi/userLampsi/l_50551_3318804060_229668.aac
  // http://lampsifmlive.mdc.akamaized.net/strmLampsi/userLampsi/l_50551_3318810050_229669.aac
  // go back to first digit:                                                        ∧

  int16_t len = strlen(m_linesWithSeqNr[0]) - 1;
  int16_t qm = indexOf(m_linesWithSeqNr[0], "?", 0);
  if (qm > 0)
    len = qm;  // If we find a question mark, look to the left of it

  char* pEnd;
  uint64_t MediaSeq = UINT64_MAX;
  char llasc[21];  // uint64_t max = 18,446,744,073,709,551,615  thats 20 chars + \0

  for (int16_t pos = len; pos >= 0; pos--)
  {
    if (isdigit(m_linesWithSeqNr[0][pos]))
    {
      while (pos >= 0 && isdigit(m_linesWithSeqNr[0][pos]))
        pos--;
      pos++;
      uint64_t a, b, c;
      a = strtoull(m_linesWithSeqNr[0] + pos, &pEnd, 10);
      b = a + 1;
      c = b + 1;
      lltoa(b, llasc, 10);
      int16_t idx_b = indexOf(m_linesWithSeqNr[1], llasc, pos - 1);
      while (idx_b > 0 && m_linesWithSeqNr[1][idx_b - 1] == '0')
      {
        idx_b--;
      }  // Jump at the beginning of the leading zeros, if any
      lltoa(c, llasc, 10);
      int16_t idx_c = indexOf(m_linesWithSeqNr[2], llasc, pos - 1);
      while (idx_c > 0 && m_linesWithSeqNr[2][idx_c - 1] == '0')
      {
        idx_c--;
      }  // Jump at the beginning of the leading zeros, if any
      if (idx_b > 0 && idx_c > 0 && idx_b - pos < 3 && idx_c - pos < 3)
      {  // idx_b and idx_c must be positive and near pos
        MediaSeq = a;
        log_i("media sequence number: %llu", MediaSeq);
        break;
      }
    }
  }
  vector_clear_and_shrink(m_linesWithSeqNr);
  return MediaSeq;
}


bool Audio::STfromEXTINF(char* str)
{
  int t1, t2, t3, n0 = 0, n1 = 0, n2 = 0;

  t1 = indexOf(str, "title", 0);
  if (t1 > 0)
  {
    strcpy(m_chbuf, "StreamTitle=");
    n0 = 12;
    t2 = t1 + 7;  // title="
    t3 = indexOf(str, "\"", t2);
    while (t3 > t2 && str[t3 - 1] == '\\')
    {
      t3 = indexOf(str, "\"", t3 + 1);
    }
    if (t2 < 0 || t2 > t3)
      return false;
    n1 = t3 - t2;
    strncpy(m_chbuf + n0, str + t2, n1);
    m_chbuf[n0 + n1] = '\0';
  }
  t1 = indexOf(str, "artist", 0);
  if (t1 > 0)
  {
    strcpy(m_chbuf + n0 + n1, " - ");
    n1 += 3;
    t2 = indexOf(str, "=\"", t1);
    if (t2 < 0)
      return false;

    t2 += 2;
    t3 = indexOf(str, "\"", t2);
    if (t2 < 0 || t2 > t3)
      return false;
    n2 = t3 - t2;
    strncpy(m_chbuf + n0 + n1, str + t2, n2);
    m_chbuf[n0 + n1 + n2] = '\0';
  }
  return n0 || n2;
}


void Audio::processWebStreamTS()
{
  uint32_t availableBytes = 0;  // available bytes in stream
  uint8_t ts_packetStart = 0;
  uint8_t ts_packetLength = 0;
  uint8_t packet_budget = 8;
  const uint32_t start_threshold = min(60000U, (uint32_t)InBuff.getBufsize() / 2);

  // first call, set some values to default ———————————————————————————————————
  if (m_f_firstCall)
  {  // runs only ont time per connection, prepare for start
    m_f_firstCall = false;
    m_f_m3u8data = true;
    web_f_firstPacket = true;
    web_f_chunkFinished = false;
    web_f_nextRound = false;
    webts_byteCounter = 0;
    resetHlsChunkState();
    m_t0 = millis();
    ts_packetPtr = 0;
  }  // —————————————————————————————————————————————————————————————————————————

  if (m_dataMode != AUDIO_DATA)
    return;  // guard

nextRound:
  web_f_nextRound = false;
  if (InBuff.freeSpace() < TS_PACKET_SIZE)
    return;
  if (m_f_chunked && !prepareHlsChunk())
  {
    if (!m_f_running)
      return;
    goto processState;
  }
  if (_hls_body_complete)
  {
    web_f_chunkFinished = true;
    goto processState;
  }
  availableBytes = _client->available();
  if (availableBytes)
  {
    uint32_t minAvBytes = min(availableBytes, (uint32_t)(TS_PACKET_SIZE - ts_packetPtr));
    if (m_f_chunked)
      minAvBytes = min(minAvBytes, _hls_chunk_remaining);
    else if (m_contentlength)
      minAvBytes = min(minAvBytes, m_contentlength - webts_byteCounter);

    int res = _client->read(ts_packet + ts_packetPtr, minAvBytes);
    if (res > 0)
    {
      ts_packetPtr += res;
      webts_byteCounter += res;
      if (m_f_chunked)
        _hls_chunk_remaining -= res;
      else if (m_contentlength && webts_byteCounter == m_contentlength)
        _hls_body_complete = true;
      if (ts_packetPtr < TS_PACKET_SIZE)
        goto processState;
      ts_packetPtr = 0;
      if (web_f_firstPacket)
      {  // search for ID3 Header in the first packet
        web_f_firstPacket = false;
        const size_t ID3_HeaderSize = process_m3u8_ID3_Header(ts_packet);
        if (ID3_HeaderSize > TS_PACKET_SIZE)
        {
          log_e("ID3 Header is too big");
          stopSong();
          return;
        }
        if (ID3_HeaderSize)
        {
          memmove(ts_packet, &ts_packet[ID3_HeaderSize], TS_PACKET_SIZE - ID3_HeaderSize);
          ts_packetPtr = TS_PACKET_SIZE - ID3_HeaderSize;
          return;
        }
      }
      ts_parsePacket(&ts_packet[0], &ts_packetStart, &ts_packetLength);
      if ((size_t)ts_packetStart + ts_packetLength > TS_PACKET_SIZE)
      {
        log_e("invalid TS payload");
        stopSong();
        return;
      }

      if (ts_packetLength)
      {
        size_t ws = InBuff.writeSpace();
        if (ws >= ts_packetLength)
        {
          memcpy(InBuff.getWritePtr(), ts_packet + ts_packetStart, ts_packetLength);
          InBuff.bytesWritten(ts_packetLength);
          web_f_nextRound = true;
        }
        else
        {
          memcpy(InBuff.getWritePtr(), ts_packet + ts_packetStart, ws);
          InBuff.bytesWritten(ws);
          memcpy(InBuff.getWritePtr(), &ts_packet[ws + ts_packetStart], ts_packetLength - ws);
          InBuff.bytesWritten(ts_packetLength - ws);
        }
      }
    }
  }
  else if (!m_f_chunked && !_client->connected())
  {
    if (m_contentlength && webts_byteCounter < m_contentlength)
    {
      log_e("HLS segment ended early");
      stopSong();
      return;
    }
    _hls_body_complete = true;
  }
processState:
  if (_hls_body_complete)
  {
    if (ts_packetPtr)
    {
      log_e("incomplete TS packet");
      stopSong();
      return;
    }
    web_f_chunkFinished = true;
    web_f_nextRound = false;
  }
  if (web_f_chunkFinished)
  {
    if (InBuff.bufferFilled() < start_threshold)
    {
      web_f_chunkFinished = false;
      m_f_continue = true;
    }
  }

  // if the buffer is often almost empty issue a warning - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_stream && !_hls_body_complete)
  {
    if (streamDetection(availableBytes))
      goto exit;
  }

  // buffer fill routine  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (InBuff.bufferFilled() > start_threshold && !m_f_stream)
  {                     // waiting for buffer filled
    m_f_stream = true;  // ready to play the audio data
    uint16_t filltime = millis() - m_t0;
    log_i("stream ready");
    log_i("buffer filled in %d ms", filltime);
  }
  if (web_f_nextRound && --packet_budget)
  {
    goto nextRound;
  }
exit:
  return;
}


void Audio::processWebStreamHLS()
{
  const uint16_t maxFrameSize = InBuff.getMaxBlockSize();  // every mp3/aac frame is not bigger
  uint16_t ID3BuffSize = 1024;
  if (m_f_psramFound)
    ID3BuffSize = 4096;
  uint32_t availableBytes = 0;

  // first call, set some values to default - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_firstCall)
  {  // runs only ont time per connection, prepare for start
    m_f_firstCall = false;
    m_f_m3u8data = true;
    hsl_f_chunkFinished = false;
    hsl_byteCounter = 0;
    resetHlsChunkState();
    hsl_ID3WritePtr = 0;
    hsl_ID3ReadPtr = 0;
    m_t0 = millis();
    hsl_firstBytes = true;
    x_ps_free(&hsl_ID3Buff);
    hsl_ID3Buff = (uint8_t*)malloc(ID3BuffSize);
    if (!hsl_ID3Buff)
    {
      log_e("oom");
      stopSong();
      return;
    }
    m_controlCounter = 0;
  }

  if (m_dataMode != AUDIO_DATA)
    return;  // guard

  if (!_hls_body_complete && (!m_f_chunked || prepareHlsChunk()))
  {
    availableBytes = _client->available();
    if (m_f_chunked)
      availableBytes = min(availableBytes, _hls_chunk_remaining);
    else if (m_contentlength)
      availableBytes = min(availableBytes, m_contentlength - hsl_byteCounter);

    if (availableBytes)
    {
      size_t to_read;
      uint8_t* destination;
      if (hsl_firstBytes)
      {
        to_read = min((size_t)availableBytes, (size_t)(ID3BuffSize - hsl_ID3WritePtr));
        destination = hsl_ID3Buff + hsl_ID3WritePtr;
      }
      else
      {
        to_read = min((size_t)availableBytes, InBuff.writeSpace());
        destination = InBuff.getWritePtr();
      }
      if (to_read)
      {
        const int read = _client->read(destination, to_read);
        if (read > 0)
        {
          if (hsl_firstBytes)
            hsl_ID3WritePtr += read;
          else
            InBuff.bytesWritten(read);
          hsl_byteCounter += read;
          if (m_f_chunked)
            _hls_chunk_remaining -= read;
          else if (m_contentlength && hsl_byteCounter == m_contentlength)
            _hls_body_complete = true;
        }
      }
    }
    else if (!m_f_chunked && !_client->connected())
    {
      if (m_contentlength && hsl_byteCounter < m_contentlength)
      {
        log_e("HLS segment ended early");
        stopSong();
        return;
      }
      _hls_body_complete = true;
    }
  }
  if (!m_f_running)
    return;

  if (hsl_firstBytes && (hsl_ID3WritePtr >= 10 || _hls_body_complete))
  {
    const bool has_id3 = hsl_ID3WritePtr >= 3 && memcmp(hsl_ID3Buff, "ID3", 3) == 0;
    if (has_id3)
    {
      if (hsl_ID3WritePtr < 10)
      {
        log_e("incomplete HLS ID3 header");
        stopSong();
        return;
      }
      const size_t tag_size = 10 + bigEndian(hsl_ID3Buff + 6, 4, 7);
      if (tag_size > ID3BuffSize || (_hls_body_complete && tag_size > hsl_ID3WritePtr))
      {
        log_e("HLS ID3 header exceeds buffer or segment");
        stopSong();
        return;
      }
      if (hsl_ID3WritePtr < tag_size)
        goto processHlsState;
      if (m_controlCounter < 100 && hsl_ID3ReadPtr < tag_size)
      {
        const int res = read_ID3_Header(&hsl_ID3Buff[hsl_ID3ReadPtr], tag_size - hsl_ID3ReadPtr);
        if (res < 0 || (size_t)res > tag_size - hsl_ID3ReadPtr)
        {
          log_e("invalid HLS ID3 header");
          stopSong();
          return;
        }
        hsl_ID3ReadPtr += res;
        if (m_controlCounter < 100 && hsl_ID3ReadPtr < tag_size)
          goto processHlsState;
      }
      hsl_ID3ReadPtr = tag_size;
    }
    else
      hsl_ID3ReadPtr = 0;
    m_controlCounter = 100;

    const size_t remaining = hsl_ID3WritePtr - hsl_ID3ReadPtr;
    if (InBuff.freeSpace() < remaining)
      goto processHlsState;
    const size_t first = min(remaining, InBuff.writeSpace());
    memcpy(InBuff.getWritePtr(), hsl_ID3Buff + hsl_ID3ReadPtr, first);
    InBuff.bytesWritten(first);
    if (remaining > first)
    {
      memcpy(InBuff.getWritePtr(), hsl_ID3Buff + hsl_ID3ReadPtr + first, remaining - first);
      InBuff.bytesWritten(remaining - first);
    }
    x_ps_free(&hsl_ID3Buff);
    hsl_firstBytes = false;
  }

processHlsState:
  if (_hls_body_complete && !hsl_firstBytes)
    hsl_f_chunkFinished = true;
  if (hsl_f_chunkFinished)
  {
    const uint32_t threshold = min(50000U, (uint32_t)InBuff.getBufsize() / 2);
    if (InBuff.bufferFilled() < threshold)
    {
      hsl_f_chunkFinished = false;
      m_f_continue = true;
    }
  }

  // if the buffer is often almost empty issue a warning or try a new connection - - - - - - - - - - - - - - - - - - -
  if (m_f_stream && !_hls_body_complete)
  {
    if (streamDetection(availableBytes))
      return;
  }

  if (InBuff.bufferFilled() > maxFrameSize && !m_f_stream)
  {                     // waiting for buffer filled
    m_f_stream = true;  // ready to play the audio data
    uint16_t filltime = millis() - m_t0;
    log_i("stream ready");
    log_i("buffer filled in %u ms", filltime);
  }
  return;
}


bool Audio::ts_parsePacket(uint8_t* packet, uint8_t* packetStart, uint8_t* packetLength)
{
  if (packet == NULL)
  {
    for (int i = 0; i < PID_ARRAY_LEN; i++)
      pidsOfPMT.pids[i] = 0;
    pidsOfPMT.number = 0;
    PES_DataLength = 0;
    pidOfAAC = 0;
    parsepack_fillData = 0;
    return true;
  }

  *packetStart = 0;
  *packetLength = 0;
  if (packet[0] != 0x47)
  {
    log_e("ts SyncByte not found, first bytes are 0x%02X 0x%02X 0x%02X 0x%02X", packet[0], packet[1], packet[2], packet[3]);
    // stopSong();
    return false;
  }
  int PID = (packet[1] & 0x1F) << 8 | (packet[2] & 0xFF);
  int PUSI = (packet[1] & 0x40) >> 6;
  int AFC = (packet[3] & 0x30) >> 4;

  int AFL = -1;
  if ((AFC & 0b10) == 0b10)
  {                          // AFC '11' Adaptation Field followed
    AFL = packet[4] & 0xFF;  // Adaptation Field Length
    if (AFL > static_cast<int>(TS_PACKET_SIZE) - 5)
      return false;
  }
  int PLS = PUSI ? 5 : 4;  // PayLoadStart, Payload Unit Start Indicator
  if (AFL >= 0)
    PLS += AFL + 1;  // skip adaption field

  if (AFC == 2)
  {  // The TS package contains only an adaptation Field and no user data.
    *packetStart = AFL + 1;
    *packetLength = 0;
    return true;
  }

  if (PID == 0)
  {
    // Program Association Table (PAT) - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    pidsOfPMT.number = 0;
    pidOfAAC = 0;

    int startOfProgramNums = 8;
    int lengthOfPATValue = 4;
    if (PLS + 2 >= TS_PACKET_SIZE)
      return false;

    int sectionLength = ((packet[PLS + 1] & 0x0F) << 8) | (packet[PLS + 2] & 0xFF);
    int program_map_PID;
    int indexOfPids = 0;
    for (int i = startOfProgramNums; i + 5 <= sectionLength; i += lengthOfPATValue)
    {
      if (PLS + i + 3 >= TS_PACKET_SIZE)
        return false;

      if (indexOfPids < PID_ARRAY_LEN)
      {
        program_map_PID = ((packet[PLS + i + 2] & 0x1F) << 8) | (packet[PLS + i + 3] & 0xFF);
        pidsOfPMT.pids[indexOfPids++] = program_map_PID;
      }
    }
    pidsOfPMT.number = indexOfPids;
    *packetStart = 0;
    *packetLength = 0;
    return true;
  }
  else if (PID == pidOfAAC)
  {
    uint8_t posOfPacketStart = 4;
    if (AFL >= 0)
    {
      posOfPacketStart = 5 + AFL;
    }
    // Packetized Elementary Stream (PES) - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    if (PES_DataLength > 0)
    {
      if (posOfPacketStart + parsepack_fillData > TS_PACKET_SIZE)
        return false;

      *packetStart = posOfPacketStart + parsepack_fillData;
      *packetLength = TS_PACKET_SIZE - posOfPacketStart - parsepack_fillData;
      parsepack_fillData = 0;
      PES_DataLength -= (*packetLength);
      return true;
    }
    else
    {
      if (posOfPacketStart + 3 > TS_PACKET_SIZE)
        return false;

      int firstByte = packet[posOfPacketStart] & 0xFF;
      int secondByte = packet[posOfPacketStart + 1] & 0xFF;
      int thirdByte = packet[posOfPacketStart + 2] & 0xFF;
      if (firstByte == 0x00 && secondByte == 0x00 && thirdByte == 0x01)
      {  // Packet start code prefix
        // --------------------------------------------------------------------------------------------------------
        // posOfPacketStart + 0...2     0x00, 0x00, 0x01                                          PES-Startcode
        //---------------------------------------------------------------------------------------------------------
        // posOfPacketStart + 3         0xE0 (Video) od 0xC0 (Audio)                              StreamID
        //---------------------------------------------------------------------------------------------------------
        // posOfPacketStart + 4...5     0xLL, 0xLL                                                PES Packet length
        //---------------------------------------------------------------------------------------------------------
        // posOfPacketStart + 6...7                                                               PTS/DTS Flags
        //---------------------------------------------------------------------------------------------------------
        // posOfPacketStart + 8         0xXX                                                      header length
        //---------------------------------------------------------------------------------------------------------

        if (posOfPacketStart + 9 > TS_PACKET_SIZE)
          return false;

        uint8_t StreamID = packet[posOfPacketStart + 3] & 0xFF;
        if (StreamID >= 0xE0 && StreamID <= 0xEF)
        {
          log_e("video stream!");
          return false;
        }
        int PES_PacketLength = ((packet[posOfPacketStart + 4] & 0xFF) << 8) + (packet[posOfPacketStart + 5] & 0xFF);
        uint8_t PES_HeaderDataLength = packet[posOfPacketStart + 8] & 0xFF;

        PES_DataLength = PES_PacketLength;
        int startOfData = PES_HeaderDataLength + 9;
        if (posOfPacketStart + startOfData >= TS_PACKET_SIZE)
        {  // only fillers in packet
          *packetStart = 0;
          *packetLength = 0;
          PES_DataLength -= (PES_HeaderDataLength + 3);
          parsepack_fillData = (posOfPacketStart + startOfData) - TS_PACKET_SIZE;
          return true;
        }
        *packetStart = posOfPacketStart + startOfData;
        *packetLength = TS_PACKET_SIZE - posOfPacketStart - startOfData;
        PES_DataLength -= (*packetLength);
        PES_DataLength -= (PES_HeaderDataLength + 3);
        return true;
      }
      if (firstByte == 0 && secondByte == 0 && thirdByte == 0)
      {
        // PES packet startcode prefix is 0x000000
        // skip such packets
        return true;
      }
    }
    *packetStart = 0;
    *packetLength = 0;
    log_e("PES not found");
    return false;
  }
  else if (pidsOfPMT.number)
  {
    //  Program Map Table (PMT) - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    for (int i = 0; i < pidsOfPMT.number; i++)
    {
      if (PID == pidsOfPMT.pids[i])
      {
        int staticLengthOfPMT = 12;
        if (PLS + 11 >= TS_PACKET_SIZE)
          return false;

        int sectionLength = ((packet[PLS + 1] & 0x0F) << 8) | (packet[PLS + 2] & 0xFF);
        int programInfoLength = ((packet[PLS + 10] & 0x0F) << 8) | (packet[PLS + 11] & 0xFF);
        int cursor = staticLengthOfPMT + programInfoLength;
        while (cursor < sectionLength - 1)
        {
          if (PLS + cursor + 4 >= TS_PACKET_SIZE)
            return false;

          int streamType = packet[PLS + cursor] & 0xFF;
          int elementaryPID = ((packet[PLS + cursor + 1] & 0x1F) << 8) | (packet[PLS + cursor + 2] & 0xFF);

          if (streamType == 0x0F || streamType == 0x11 || streamType == 0x04)
          {
            pidOfAAC = elementaryPID;
          }
          int esInfoLength = ((packet[PLS + cursor + 3] & 0x0F) << 8) | (packet[PLS + cursor + 4] & 0xFF);
          cursor += 5 + esInfoLength;
        }
      }
    }
    *packetStart = 0;
    *packetLength = 0;
    return true;
  }
  // PES received before PAT and PMT seen
  *packetStart = 0;
  *packetLength = 0;
  return false;
}


size_t Audio::process_m3u8_ID3_Header(uint8_t* packet)
{
  uint8_t ID3version;
  size_t id3Size;
  bool has_ext_header = false;

  if (specialIndexOf(packet, "ID3", 4) != 0)
  {  // ID3 not found
    log_i("m3u8 file has no mp3 tag");
    return 0;  // error, no ID3 signature found
  }
  ID3version = *(packet + 3);
  switch (ID3version)
  {
    case 2:
      has_ext_header = false;
      break;
    case 3:
    case 4:
      has_ext_header = (*(packet + 5) & 0x40);  // bit6 extended header
      break;
  };
  id3Size = bigEndian(&packet[6], 4, 7);  //  ID3v2 size  4 * %0xxxxxxx (shift left seven times!!)
  id3Size += 10;
  log_i("ID3 framesSize: %i", id3Size);
  log_i("ID3 version: 2.%i", ID3version);

  if (has_ext_header)
  {
    log_e("ID3 extended header in m3u8 files not supported");
    return 0;
  }
  log_i("ID3 normal frames");

  if (specialIndexOf(&packet[10], "PRIV", 5) != 0)
  {  // tag PRIV not found
    log_e("tag PRIV in m3u8 Id3 Header not found");
    return 0;
  }
  return id3Size;
}


void Audio::resetHlsChunkState()
{
  _chunk_header_size = 0;
  _chunk_header_length = 0;
  _chunk_header_state = CHUNK_SIZE;
  _chunk_header_has_digits = false;
  _chunk_header_waiting = false;
  _hls_chunk_remaining = 0;
  _hls_trailer_started_at = 0;
  _hls_trailer_length = 0;
  _hls_reading_trailers = false;
  _hls_trailer_cr = false;
  _hls_trailer_has_data = false;
  _hls_body_complete = false;
}


bool Audio::prepareHlsChunk()
{
  if (!m_f_chunked || _hls_body_complete || _hls_chunk_remaining)
    return true;

  if (!_hls_reading_trailers)
  {
    if (!readChunkSizeNonBlocking(_hls_chunk_remaining))
      return false;
    if (_hls_chunk_remaining)
      return true;
    _hls_reading_trailers = true;
    _hls_trailer_started_at = millis();
  }

  uint16_t budget = PLAYLIST_READ_BUDGET;
  while (budget && _client->available() > 0)
  {
    const int value = _client->read();
    if (value < 0)
      break;
    budget--;
    if (++_hls_trailer_length > CHUNK_HEADER_MAX_LENGTH)
      goto error;
    if (_hls_trailer_cr)
    {
      if (value != '\n')
        goto error;
      _hls_trailer_cr = false;
      if (!_hls_trailer_has_data)
      {
        _hls_body_complete = true;
        return true;
      }
      _hls_trailer_has_data = false;
    }
    else if (value == '\r')
      _hls_trailer_cr = true;
    else if (value == '\n')
      goto error;
    else
      _hls_trailer_has_data = true;
  }
  if ((!_client->connected() && _client->available() == 0) ||
      millis() - _hls_trailer_started_at > CHUNK_HEADER_TIMEOUT_MS)
    goto error;
  return false;

error:
  log_e("invalid or incomplete HLS chunk trailer");
  stopSong();
  return false;
}

