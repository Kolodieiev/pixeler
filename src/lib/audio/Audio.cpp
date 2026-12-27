/*****************************************************************************************************************************************************
    audio.cpp

    Created on: Oct 28.2018

    Updated on: May 25.2025

    Author: Wolle (schreibfaul1)
    Audio library for ESP32, ESP32-S3 or ESP32-P4
    Arduino Vers. V3 is mandatory
    external DAC is mandatory
*****************************************************************************************************************************************************/

/* Виправлення помилок, оптимізація та адаптація для Pixeler-фреймворку by Kolodieiev */

#include "Audio.h"

#include <math.h>

#include "bus/I2S_Out_Bus.h"
#include "manager/FileManager.h"

using namespace pixeler;

static constexpr size_t FRAME_SIZE_MP3 = 1600;
static constexpr size_t OUTPUT_BUFFER_SIZE = 4096 * 2;
static const char* const CODEC_NAMES[] = {"unknown", "WAV", "MP3", "AAC", "M4A", "FLAC", "AACP", "OGG"};

Audio::Audio()
{
  mutex_playAudioData = xSemaphoreCreateRecursiveMutex();
}


bool Audio::begin()
{
  clientsecure.setInsecure();

  _is_initialized = false;
  if (!mutex_playAudioData)
  {
    log_e("Failed to create audio mutex");
    return false;
  }
  m_f_psramFound = psramInit();

  m_chbufSize = 4096;
  m_ibuffSize = 4096;
  x_ps_free(&m_chbuf);
  x_ps_free(&m_ibuff);
  x_ps_free(&m_outBuff);
  x_ps_free(&m_lastHost);
  m_outBuff = (int16_t*)x_ps_malloc(OUTPUT_BUFFER_SIZE * sizeof(int16_t));
  m_chbuf = (char*)x_ps_malloc(m_chbufSize);
  m_ibuff = (char*)x_ps_malloc(m_ibuffSize);

  if (!m_chbuf || !m_outBuff || !m_ibuff)
  {
    x_ps_free(&m_chbuf);
    x_ps_free(&m_ibuff);
    x_ps_free(&m_outBuff);
    return false;
  }

  m_sampleRate = 44100;

  computeLimit();  // first init, vol = 21, vol_steps = 21

  _is_initialized = _i2s_out.init(m_sampleRate);
  return _is_initialized;
}


Audio::~Audio()
{
  _i2s_out.deinit();

  setDefaults(false);

  x_ps_free(&m_playlistBuff);
  x_ps_free(&m_chbuf);
  x_ps_free(&m_lastHost);
  x_ps_free(&m_outBuff);
  x_ps_free(&m_ibuff);
  x_ps_free(&m_lastM3U8host);
  x_ps_free(&hsl_ID3Buff);

  if (mutex_playAudioData)
    vSemaphoreDelete(mutex_playAudioData);

  _fs.closeFile(_audio_file);
}


bool Audio::initInBuff()
{
  if (!InBuff.isInitialized())
  {
    size_t size = InBuff.init();
    if (size > 0)
    {
      log_i("PSRAM %sfound, inputBufferSize: %u bytes", psramInit() ? "" : "not ", size - 1);
    }
    else
      return false;
  }
  InBuff.changeMaxBlockSize(FRAME_SIZE_MP3);
  return true;
}


void Audio::reconfigI2S()
{
  const uint32_t sample_rate = m_codec != CODEC_WAV && m_bitsPerSample == 8 && m_channels == 2 ? m_sampleRate * 2 : m_sampleRate;
  _i2s_out.reconfigSampleRate(sample_rate);
}


bool Audio::setDefaults(bool initialize_buffer)
{
  stopSong();
  portENTER_CRITICAL(&_equalizer_lock);
  _equalizer_generation++;
  portEXIT_CRITICAL(&_equalizer_lock);
  const bool buffer_ready = !initialize_buffer || initInBuff();
  if (InBuff.isInitialized())
    InBuff.resetBuffer();
  mp3_decoder.freeBuffers();
  flac_decoder.freeBuffers();
  aac_decoder.freeBuffers();
  if (m_outBuff)
    memset(m_outBuff, 0, OUTPUT_BUFFER_SIZE * sizeof(int16_t));  // Clear OutputBuffer
  x_ps_free(&m_playlistBuff);
  vector_clear_and_shrink(m_playlistURL);
  vector_clear_and_shrink(m_playlistContent);
  m_hashQueue.clear();
  m_hashQueue.shrink_to_fit();  // uint32_t vector
  client.stop();
  clientsecure.stop();
  _client = static_cast<WiFiClient*>(&client); /* default to *something* so that no NULL deref can happen */
  ts_parsePacket(0, 0, 0);                     // reset ts routine
  x_ps_free(&m_lastM3U8host);
  x_ps_free(&hsl_ID3Buff);

  log_i("buffers freed, free Heap: %lu bytes", (long unsigned int)ESP.getFreeHeap());

  m_f_timeout = false;
  _http_header_active = false;
  m_f_chunked = false;  // Assume not chunked
  m_f_playing = false;
  //    m_f_ssl = false;
  m_f_metadata = false;
  m_f_firstCall = true;         // InitSequence for processWebstream and processLocalFile
  m_f_firstCurTimeCall = true;  // InitSequence for computeAudioTime
  m_f_firstM3U8call = true;     // InitSequence for parsePlaylist_M3U8
  m_f_firstPlayCall = true;     // InitSequence for playAudioData
                                //    m_f_running = false;       // already done in stopSong
  m_f_exthdr = false;           // ID3 extended header
  m_f_m3u8data = false;         // set again in processM3U8entries() if necessary
  m_f_continue = false;
  m_f_ts = false;
  m_f_ogg = false;
  m_f_m4aID3dataAreRead = false;
  m_f_stream = false;
  m_f_decode_ready = false;
  m_f_eof = false;
  m_f_ID3v1TagFound = false;
  m_f_lockInBuffer = false;

  m_streamType = ST_NONE;
  m_codec = CODEC_NONE;
  m_playlistFormat = FORMAT_NONE;
  m_dataMode = AUDIO_NONE;
  m_resumeFilePos = -1;
  m_audioCurrentTime = 0;  // Reset playtimer
  m_audioFileDuration = 0;
  m_audioDataStart = 0;
  m_audioDataSize = 0;
  m_avr_bitrate = 0;     // the same as m_bitrate if CBR, median if VBR
  m_bitRate = 0;         // Bitrate still unknown
  m_contentlength = 0;   // If Content-Length is known, count it
  m_metaint = 0;         // No metaint yet
  m_controlCounter = 0;  // Status within readID3data() and readWaveHeader()
  flac_retvalue = 0;
  m_channels = 2;        // assume stereo #209
  m_streamTitleHash = 0;
  _file_size = 0;
  m_haveNewFilePos = 0;
  m_validSamples = 0;
  playchunk_count = 0;
  _id3_skip_remaining = 0;
  m_M4A_chConfig = 0;
  m_M4A_objectType = 0;
  m_M4A_sampleRate = 0;
  m_sumBytesDecoded = 0;
  _file_name = emptyString;

  if (m_f_reset_m3u8Codec)
  {
    m_m3u8Codec = CODEC_AAC;
  }  // reset to default
  m_f_reset_m3u8Codec = true;
  return buffer_ready;
}


void Audio::loop()
{
  if (!m_f_running)
    return;

  if (xSemaphoreTakeRecursive(mutex_playAudioData, portMAX_DELAY) != pdTRUE)
    return;
  while (m_validSamples)
  {
    playChunk();
    if (m_validSamples)
      delay(10);
  }  // I2S buffer full
  playAudioData();
  xSemaphoreGiveRecursive(mutex_playAudioData);

  if (m_playlistFormat != FORMAT_M3U8)
  {  // normal process
    switch (m_dataMode)
    {
      case AUDIO_LOCALFILE:
        processLocalFile();
        break;
      case HTTP_RESPONSE_HEADER:
        if (!parseHttpResponseHeader())
        {
          if (m_f_timeout && http_headers_count < 3)
          {
            m_f_timeout = false;
            http_headers_count++;
            connecttohost(m_lastHost);
          }
        }
        else
        {
          http_headers_count = 0;
        }
        break;
      case AUDIO_PLAYLISTINIT:
        if (!readPlayListData())
          stopSong();
        break;
      case AUDIO_PLAYLISTDATA:
        if (m_playlistFormat == FORMAT_M3U)
          connecttohost(parsePlaylist_M3U());
        else if (m_playlistFormat == FORMAT_PLS)
          connecttohost(parsePlaylist_PLS());
        else if (m_playlistFormat == FORMAT_ASX)
          connecttohost(parsePlaylist_ASX());
        break;
      case AUDIO_DATA:
        if (m_streamType == ST_WEBSTREAM)
          processWebStream();
        else if (m_streamType == ST_WEBFILE)
          processWebFile();
        break;
    }
  }
  else
  {  // m3u8 datastream only
    const char* host = NULL;
    if (no_host_timer)
    {
      if (millis() - no_host_timer < 2000)
        return;

      no_host_timer = 0;
    }
    switch (m_dataMode)
    {
      case HTTP_RESPONSE_HEADER:
        if (!parseHttpResponseHeader())
        {
          if (m_f_timeout && http_resp_count < 3)
          {
            m_f_timeout = false;
            http_resp_count++;
            m_f_reset_m3u8Codec = false;
            connecttohost(m_lastHost);
          }
        }
        else
        {
          http_resp_count = 0;
          m_f_firstCall = true;
        }
        break;
      case AUDIO_PLAYLISTINIT:
        readPlayListData();
        break;
      case AUDIO_PLAYLISTDATA:
        host = parsePlaylist_M3U8();
        if (!host)
        {
          no_host_cnt++;
          if (no_host_cnt == 2)
            no_host_timer = millis() | 1u;  // no new url? wait 2 seconds
        }
        else
        {
          no_host_cnt = 0;
          no_host_timer = 0;
        }
        if (host)
        {  // host contains the next playlist URL
          if (!httpPrint(host))
            stopSong();
        }
        else
        {  // host == NULL means connect to m3u8 URL
          if (m_lastM3U8host)
          {
            m_f_reset_m3u8Codec = false;
            if (!connecttohost(m_lastM3U8host))
              stopSong();
          }
          else
          {
            if (!httpPrint(m_lastHost))
              stopSong();
          }  // if url has no first redirection
        }
        break;
      case AUDIO_DATA:
        if (m_f_ts)
        {
          processWebStreamTS();
        }  // aac or aacp with ts packets
        else
        {
          processWebStreamHLS();
        }  // aac or aacp normal stream

        if (m_f_continue)
        {  // at this point m_f_continue is true, means processWebStream() needs more data
          m_dataMode = AUDIO_PLAYLISTDATA;
          m_f_continue = false;
        }
        break;
    }
  }
}


uint32_t Audio::stopSong()
{
  clearCover();
  m_f_lockInBuffer = true;  // wait for the decoding to finish
  uint8_t maxWait = 0;
  while (m_f_audioTaskIsDecoding)
  {
    delay(1);
    maxWait++;
    if (maxWait > 100)
      break;
  }  // in case of error wait max 100ms

  uint32_t pos = 0;
  if (m_f_running)
  {
    m_f_running = false;
    if (m_dataMode == AUDIO_LOCALFILE)
    {
      pos = getFilePos() - inBufferFilled();
    }
    if (_client->connected())
      _client->stop();
  }
  if (_audio_file)
  {
    // added this before putting 'm_f_localfile = false' in stopSong(); shoulf never occur....
    log_i("Closing audio file \"%s\"", _file_name.c_str());
    _fs.closeFile(_audio_file);
  }

  if (m_codec == CODEC_MP3)
    mp3_decoder.freeBuffers();
  else if (m_codec == CODEC_AAC || m_codec == CODEC_M4A)
    aac_decoder.freeBuffers();
  else if (m_codec == CODEC_FLAC)
    flac_decoder.freeBuffers();

  m_validSamples = 0;
  m_audioCurrentTime = 0;
  m_audioFileDuration = 0;
  m_codec = CODEC_NONE;
  m_dataMode = AUDIO_NONE;
  m_streamType = ST_NONE;
  m_playlistFormat = FORMAT_NONE;
  m_f_lockInBuffer = false;
  return pos;
}


bool Audio::pauseResume()
{
  bool retVal = false;
  if (m_dataMode == AUDIO_LOCALFILE || m_streamType == ST_WEBSTREAM || m_streamType == ST_WEBFILE)
  {
    m_f_running = !m_f_running;
    retVal = true;
    if (!m_f_running)
    {
      memset(m_outBuff, 0, OUTPUT_BUFFER_SIZE * sizeof(int16_t));  // Clear OutputBuffer
      m_validSamples = 0;
      playchunk_count = 0;
    }
  }
  return retVal;
}


bool Audio::isRunning() const
{
  return m_f_running;
}


bool Audio::setAudioPlayPosition(uint16_t sec)
{
  if (m_dataMode != AUDIO_LOCALFILE || !m_avr_bitrate)
    return false;

  if (sec > getAudioFileDuration())
    sec = getAudioFileDuration();

  uint32_t filepos = m_audioDataStart + (m_avr_bitrate * sec / 8);
  return setFilePos(filepos);
}


bool Audio::setFilePos(uint32_t pos)
{
  if (m_dataMode != AUDIO_LOCALFILE || m_codec == CODEC_AAC || !_audio_file || !m_avr_bitrate)
    return false;

  uint32_t startAB = m_audioDataStart;                  // audioblock begin
  uint32_t endAB = m_audioDataStart + m_audioDataSize;  // audioblock end

  if (pos < (int32_t)startAB)
    pos = startAB;
  else if (pos >= (int32_t)endAB)
    pos = endAB;

  m_validSamples = 0;
  m_resumeFilePos = pos;
  return true;
}


bool Audio::setTimeOffset(int sec)
{  // fast forward or rewind the current position in seconds
  if (m_dataMode != AUDIO_LOCALFILE || m_codec == CODEC_AAC || !_audio_file || !m_avr_bitrate)
    return false;

  const uint32_t bytes_per_second = m_avr_bitrate / 8;
  const uint32_t start = min(m_audioDataStart, static_cast<uint32_t>(_file_size));
  const uint32_t end = start + min(static_cast<uint32_t>(m_audioDataSize), static_cast<uint32_t>(_file_size) - start);
  const uint32_t file_pos = getFilePos();
  const uint32_t buffered = inBufferFilled();
  uint32_t pos = file_pos > buffered ? file_pos - buffered : 0;
  pos = max(start, min(pos, end));

  if (sec < 0)
  {
    const uint32_t seconds = 0u - static_cast<uint32_t>(sec);
    pos = bytes_per_second && seconds > (pos - start) / bytes_per_second ? start : pos - seconds * bytes_per_second;
  }
  else
  {
    const uint32_t seconds = static_cast<uint32_t>(sec);
    pos = bytes_per_second && seconds > (end - pos) / bytes_per_second ? end : pos + seconds * bytes_per_second;
  }
  return setFilePos(pos);
}


uint32_t Audio::getFileSize()
{  // returns the size of webfile or local file
  if (!_audio_file)
  {
    if (m_contentlength > 0)
    {
      return m_contentlength;
    }
    return 0;
  }
  return _file_size;
}


uint32_t Audio::getFilePos()
{
  if (m_dataMode == AUDIO_LOCALFILE)
  {
    if (!_audio_file)
      return 0;

    return _fs.getPos(_audio_file);
  }

  if (m_streamType == ST_WEBFILE)
  {
    return m_webFilePos;
  }

  return 0;
}


uint32_t Audio::getAudioDataStartPos()
{
  if (m_dataMode == AUDIO_LOCALFILE)
  {
    if (!_audio_file)
      return 0;
    return m_audioDataStart;
  }
  if (m_streamType == ST_WEBFILE)
  {
    return m_audioDataStart;
  }
  return 0;
}


uint32_t Audio::getAudioFileDuration()
{
  if (!m_avr_bitrate)
    return 0;
  if (m_playlistFormat == FORMAT_M3U8)
    return 0;
  if (m_dataMode == AUDIO_LOCALFILE)
  {
    if (!m_audioDataSize)
      return 0;
  }
  if (m_streamType == ST_WEBFILE)
  {
    if (!m_contentlength)
      return 0;
  }
  return m_audioFileDuration;
}


uint32_t Audio::getAudioCurrentTime()
{  // return current time in seconds
  return roundf(m_audioCurrentTime);
}


String Audio::getStreamTitle() const
{
  return _stream_title;
}


bool Audio::hasNewStreamTitle() const
{
  return _is_stream_title_updated;
}


void Audio::resetStreamTitleState()
{
  _is_stream_title_updated = false;
}


bool Audio::setSampleRate(uint32_t sampRate)
{
  if (!sampRate)
    sampRate = 44100;  // fuse, if there is no value -> set default #209
  m_sampleRate = sampRate;
  return true;
}


uint32_t Audio::getSampleRate()
{
  return m_sampleRate;
}


bool Audio::setBitsPerSample(int bits)
{
  if ((bits != 16) && (bits != 8))
    return false;
  m_bitsPerSample = bits;
  return true;
}


uint8_t Audio::getBitsPerSample()
{
  return m_bitsPerSample;
}


bool Audio::setChannels(int ch)
{
  m_channels = ch;
  return true;
}


uint8_t Audio::getChannels()
{
  if (m_channels == 0)
  {  // this should not happen! #209
    m_channels = 2;
  }
  return m_channels;
}


bool Audio::setBitrate(int br)
{
  m_bitRate = br;
  if (br)
    return true;
  return false;
}


uint32_t Audio::getBitRate(bool avg)
{
  if (avg)
    return m_avr_bitrate;
  return m_bitRate;
}


const char* Audio::getCodecname() const
{
  return CODEC_NAMES[m_codec];
}


uint32_t Audio::inBufferFilled()
{
  // current audio input buffer fillsize in bytes
  return InBuff.bufferFilled();
}


uint32_t Audio::inBufferFree()
{
  // current audio input buffer free space in bytes
  return InBuff.freeSpace();
}


uint32_t Audio::inBufferSize()
{
  // current audio input buffer size in bytes
  return InBuff.getBufsize();
}


void Audio::setBufferSize(size_t mbs)
{
  // set audio input buffer size in bytes
  return InBuff.setBufsize(mbs);
}


void Audio::printProcessLog(int r, const char* s)
{
  const char* e;
  const char* f = "";
  uint8_t logLevel;  // 1 Error, 2 Warn, 3 Info,
  switch (r)
  {
    case AUDIOLOG_PATH_IS_NULL:
      e = "The path ore file name is empty";
      logLevel = 1;
      break;
    case AUDIOLOG_FILE_NOT_FOUND:
      e = "File doesn't exist: ";
      logLevel = 1;
      f = s;
      break;
    case AUDIOLOG_M4A_ATOM_NOT_FOUND:
      e = "m4a atom ilst not found: ";
      logLevel = 3;
      f = s;
      break;

    default:
      e = "UNKNOWN EVENT";
      logLevel = 3;
      break;
  }

  if (logLevel == 1)
  {
    log_e("ERROR: %s%s", e, f);
  }
  else
  {
    log_i("INFO: %s%s", e, f);
  }
}

