#include "Audio.h"

#include "manager/FileManager.h"
#include "manager/res/JpegLoader.h"
#include "manager/res/PngLoader.h"
#include "util/string_util.h"

using namespace pixeler;

static constexpr size_t OGG_PROBE_LENGTH = 67;

bool Audio::connecttoFS(const char* path, int32_t fileStartPos)
{
  if (!_is_initialized)
  {
    log_e("Audio is not initialized");
    return false;
  }

  if (xSemaphoreTakeRecursive(mutex_playAudioData, pdMS_TO_TICKS(300)) != pdTRUE)
  {
    log_e("Failed to lock audio mutex");
    return false;
  }
  bool res = false;
  int16_t dotPos;
  m_fileStartPos = fileStartPos;
  uint8_t codec = CODEC_NONE;

  if (!path)
  {
    printProcessLog(AUDIOLOG_PATH_IS_NULL);
    goto exit;
  }  // guard

  dotPos = lastIndexOf(path, ".");
  if (dotPos == -1)
  {
    log_i("No file extension found");
    goto exit;
  }  // guard

  if (!setDefaults())
  {
    log_e("Failed to initialize input buffer");
    goto exit;
  }

  if (endsWith(path, ".mp3"))
    codec = CODEC_MP3;
  else if (endsWith(path, ".m4a"))
    codec = CODEC_M4A;
  else if (endsWith(path, ".aac"))
    codec = CODEC_AAC;
  else if (endsWith(path, ".wav"))
    codec = CODEC_WAV;
  else if (endsWith(path, ".flac"))
    codec = CODEC_FLAC;
  else if (endsWith(path, ".ogg"))
  {
    codec = CODEC_OGG;
    m_f_ogg = true;
  }
  else if (endsWith(path, ".oga"))
  {
    codec = CODEC_OGG;
    m_f_ogg = true;
  }
  else
  {
    log_i("The %s format is not supported", path + dotPos);
    goto exit;
  }  // guard

  {
    _audio_file = _fs.openFile(path, "rb");
    if (!_audio_file)
    {
      printProcessLog(AUDIOLOG_FILE_NOT_FOUND, path);
      goto exit;
    }

    log_i("Reading file: \"%s\"", path);

    _file_size = _fs.getFileSize(path);
  }

  _file_name = path;
  m_dataMode = AUDIO_LOCALFILE;

  res = initializeDecoder(codec);
  if (res)
  {
    m_codec = codec;
    m_f_running = true;
  }
  else
    _fs.closeFile(_audio_file);

exit:
  xSemaphoreGiveRecursive(mutex_playAudioData);
  return res;
}


void Audio::processLocalFile()
{
  if (!(_audio_file && m_f_running && m_dataMode == AUDIO_LOCALFILE))
    return;  // guard

  const uint32_t timeout = 8000;                           // ms
  const uint32_t maxFrameSize = InBuff.getMaxBlockSize();  // every mp3/aac frame is not bigger
  uint32_t availableBytes = 0;
  int32_t bytesAddedToBuffer = 0;
  int32_t offset = 0;

  if (m_f_firstCall)
  {  // runs only one time per connection, prepare for start
    m_f_firstCall = false;
    m_f_stream = false;
    loc_audioHeaderFound = false;
    loc_newFilePos = 0;
    loc_file_ctime = millis();
    if (m_codec == CODEC_M4A)
    {
      seek_m4a_stsz();  // determine the pos of atom stsz
      seek_m4a_ilst();  // looking for metadata
    }
    m_audioDataSize = 0;
    m_audioDataStart = 0;
    m_f_allDataReceived = false;
    return;
  }

  if (m_resumeFilePos >= 0 && loc_newFilePos == 0)
  {  // we have a resume file position
    if (!loc_audioHeaderFound)
    {
      log_e("timeOffset not possible");
      m_resumeFilePos = -1;
      return;
    }
    if (m_resumeFilePos < (int32_t)m_audioDataStart)
      m_resumeFilePos = m_audioDataStart;
    if (m_resumeFilePos >= (int32_t)m_audioDataStart + m_audioDataSize)
    {
      goto exit;
    }

    m_f_lockInBuffer = true;  // lock the buffer, the InBuffer must not be re-entered in playAudioData()
    while (m_f_audioTaskIsDecoding)
      delay(1);  // We can't reset the InBuffer while the decoding is in progress
    if (!_fs.seekPos(_audio_file, m_resumeFilePos))
    {
      m_f_lockInBuffer = false;
      m_resumeFilePos = -1;
      log_e("seek failed");
      return;
    }
    InBuff.resetBuffer();
    loc_newFilePos = m_resumeFilePos;
    m_f_allDataReceived = false;
    m_f_eof = false;
    m_f_ID3v1TagFound = false;
    plad_lastFrames = false;
    plad_count = 0;
    m_f_lockInBuffer = false;
    return;
  }

  if (!m_f_allDataReceived)
  {
    size_t currentFilePos = _fs.getPos(_audio_file);
    if (currentFilePos < _file_size)
    {
      size_t bytesLeftInFile = _file_size - currentFilePos;
      availableBytes = min((size_t)InBuff.writeSpace(), bytesLeftInFile);

      if (availableBytes > 0)
      {
        bytesAddedToBuffer = _fs.readFromFile(_audio_file, InBuff.getWritePtr(), availableBytes);
        if (bytesAddedToBuffer > 0)
        {
          InBuff.bytesWritten(bytesAddedToBuffer);
        }
      }

      if (_fs.getPos(_audio_file) >= _file_size)
      {
        m_f_allDataReceived = true;
      }
    }
    else
    {
      m_f_allDataReceived = true;
    }
  }

  if (loc_newFilePos)
  {  // we have a new file position
    if (InBuff.bufferFilled() < InBuff.getMaxBlockSize() && !m_f_allDataReceived)
      return;

    if (m_codec == CODEC_WAV)
    {
      while ((m_resumeFilePos % 4) != 0)
      {
        m_resumeFilePos++;
        offset++;
        if (m_resumeFilePos >= _file_size)
          goto exit;
      }
    }  // must divisible by four
    else if (m_codec == CODEC_MP3)
    {
      offset = mp3_correctResumeFilePos();
      if (offset == -1)
        offset = 0;
      mp3_decoder.clearBuffer();
    }
    else if (m_codec == CODEC_FLAC)
    {
      offset = flac_correctResumeFilePos();
      if (offset == -1)
        offset = 0;
      flac_decoder.reset();
    }
    else if (m_codec == CODEC_M4A)
    {
      offset = m4a_correctResumeFilePos();
      if (offset == -1)
        goto exit;
    }

    m_haveNewFilePos = loc_newFilePos + offset - m_audioDataStart;
    m_sumBytesDecoded = loc_newFilePos + offset - m_audioDataStart;
    loc_newFilePos = 0;
    m_resumeFilePos = -1;
    InBuff.bytesWasRead(offset);
  }

  if (!m_f_stream)
  {
    if (m_codec == CODEC_OGG)
    {  // log_e("determine correct codec here");
      const size_t available = min(InBuff.bufferFilled(), static_cast<size_t>(maxFrameSize));
      if (available < OGG_PROBE_LENGTH && !m_f_allDataReceived)
        return;

      uint8_t codec = determineOggCodec(InBuff.getReadPtr(), available);
      if (codec == CODEC_FLAC)
      {
        if (!initializeDecoder(codec))
          return;
        m_codec = CODEC_FLAC;
        return;
      }
      else
      {
        stopSong();
        return;
      }
    }
    if (m_controlCounter != 100)
    {
      if ((millis() - loc_file_ctime) > timeout)
      {
        log_e("audioHeader reading timeout");
        m_f_running = false;
        goto exit;
      }
      const size_t buffered = InBuff.bufferFilled();
      if (buffered < maxFrameSize && !m_f_allDataReceived)
        return;

      if (!buffered)
        goto exit;

      InBuff.bytesWasRead(readAudioHeader(min(buffered, static_cast<size_t>(maxFrameSize))));
      if (m_controlCounter != 100 || !m_f_running)
        return;

      if (_cover_length)
      {
        const size_t position = _fs.getPos(_audio_file);
        if (position && position <= INT32_MAX)
        {
          auto decode = _cover_is_png ? PngLoader::decode : JpegLoader::decode;
          _cover.data = decode(_audio_file, _cover_offset, _cover_length, _cover.width, _cover.height, true);
          if (!_fs.seekPos(_audio_file, position))
            goto exit;
        }
      }
      loc_audioHeaderFound = true;
      if (!m_audioDataSize)
        m_audioDataSize = _file_size;

      return;
    }
    else
    {
      m_f_stream = true;
      log_i("stream ready");
    }
  }

  if (m_fileStartPos > 0)
  {
    setFilePos(m_fileStartPos);
    m_fileStartPos = -1;
  }

  // end of file reached? - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_f_eof)
  {  // m_f_eof and m_f_ID3v1TagFound will be set in playAudioData()
    if (InBuff.bufferFilled())
    {  // something to play before stopSong()
      playChunk();
      return;
    }

    if (m_f_ID3v1TagFound)
      readID3V1Tag();
  exit:
    stopSong();
    m_audioCurrentTime = 0;
    m_audioFileDuration = 0;
    m_resumeFilePos = -1;
    m_haveNewFilePos = 0;
    m_codec = CODEC_NONE;

    if (!_file_name.isEmpty())
      log_i("End of file \"%s\"", _file_name.c_str());
  }
}

