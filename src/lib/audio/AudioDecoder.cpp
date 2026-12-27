#include "Audio.h"

#include <math.h>

#include "manager/FileManager.h"

using namespace pixeler;

static constexpr size_t FRAME_SIZE_WAV = 4096;
static constexpr size_t FRAME_SIZE_MP3 = 1600;
static constexpr size_t FRAME_SIZE_AAC = 1600;
static constexpr size_t FRAME_SIZE_FLAC = 4096 * 6;
static const char* const AAC_HEADER_FORMATS[] = {"unknown", "ADIF", "ADTS"};
static const char* const AAC_SBR_MODES[] = {
    "without SBR", "upsampled SBR", "downsampled SBR", "no SBR used, but file is upsampled by a factor 2"};

void Audio::playAudioData()
{
  if (!m_f_stream || m_f_eof || m_f_lockInBuffer || !m_f_running)
  {
    return;
  }  // guard, stream not ready or eof reached or InBuff is locked or not running
  if (m_dataMode == AUDIO_LOCALFILE && m_resumeFilePos != -1)
  {
    return;
  }  // guard, m_resumeFilePos is set (-1 is default)
  if (m_validSamples)
  {
    playChunk();
    return;
  }  // guard, play samples first
  //--------------------------------------------------------------------------------
  const size_t filled = InBuff.bufferFilled();
  const uint16_t max_block = InBuff.getMaxBlockSize();
  int32_t bytesToDecode = static_cast<int32_t>(filled);
  int16_t bytesDecoded = 0;

  if (m_f_firstPlayCall)
  {
    m_f_firstPlayCall = false;
    plad_count = 0;
    plad_oldAudioDataSize = 0;
    m_sumBytesDecoded = 0;
    plad_lastFrames = false;
  }
  //--------------------------------------------------------------------------------

  m_f_audioTaskIsDecoding = true;

  if ((m_dataMode == AUDIO_LOCALFILE || m_streamType == ST_WEBFILE) && m_playlistFormat != FORMAT_M3U8)
  {  // local file or webfile but not m3u8 file
    if (!m_audioDataSize)
      goto exit;  // no data to decode if filesize is 0
    if (m_audioDataSize != plad_oldAudioDataSize)
    {  // Special case: Metadata in ogg files are recognized by the decoder,
      if (m_f_ogg)
        m_sumBytesDecoded = 0;  // after which m_audioDataStart and m_audioDataSize are updated.
      plad_oldAudioDataSize = m_audioDataSize;
    }

    if (m_sumBytesDecoded >= m_audioDataSize)
    {
      m_f_eof = true;
      goto exit;
    }  // file end reached

    bytesToDecode = static_cast<int32_t>(m_audioDataSize - m_sumBytesDecoded);
    if (bytesToDecode < max_block * 2 && m_f_allDataReceived)
      plad_lastFrames = true;  // last frames to decode
  }
  else
  {
    if (filled < max_block && m_f_allDataReceived)
      plad_lastFrames = true;
  }

  bytesToDecode = min(static_cast<int32_t>(max_block), bytesToDecode);
  bytesToDecode = min(bytesToDecode, static_cast<int32_t>(filled));

  if (plad_lastFrames)
  {
    bytesDecoded = sendBytes(InBuff.getReadPtr(), bytesToDecode);
  }
  else
  {
    if (filled >= max_block)
      bytesDecoded = sendBytes(InBuff.getReadPtr(), bytesToDecode);
    else if (!m_f_allDataReceived)
      goto exit;
    else
      bytesDecoded = 0;  // Inbuff not filled enough
  }

  if (bytesDecoded <= 0)
  {
    if (plad_lastFrames)
    {
      m_f_eof = true;
      goto exit;
    }  // end of file reached
    plad_count++;
    delay(50);  // wait for data
    if (plad_count == 10)
    {
      if (m_f_allDataReceived)
        m_f_eof = true;
    }  // maybe slow stream
    goto exit;  // syncword at pos0
  }
  plad_count = 0;

  InBuff.bytesWasRead(bytesDecoded);
  if (m_controlCounter == 100)
    m_sumBytesDecoded += bytesDecoded;
  if (m_codec == CODEC_MP3 && m_audioDataSize - m_sumBytesDecoded == 128)
  {
    m_f_ID3v1TagFound = true;
    m_f_eof = true;
  }
  if (m_f_allDataReceived && InBuff.bufferFilled() == 0)
  {
    m_f_eof = true;  // end of file reached
  }

exit:
  m_f_audioTaskIsDecoding = false;
  return;
}


bool Audio::initializeDecoder(uint8_t codec)
{
  uint32_t gfH = 0;
  uint32_t hWM = 0;
  switch (codec)
  {
    case CODEC_MP3:
      if (!mp3_decoder.isInit())
      {
        if (!mp3_decoder.allocateBuffers())
        {
          log_i("The MP3Decoder could not be initialized");
          goto exit;
        }
        gfH = ESP.getFreeHeap();
        hWM = uxTaskGetStackHighWaterMark(NULL);
        log_i("MP3Decoder has been initialized, free Heap: %lu bytes , free stack %lu DWORDs", (long unsigned int)gfH, (long unsigned int)hWM);
        InBuff.changeMaxBlockSize(FRAME_SIZE_MP3);
      }
      break;
    case CODEC_AAC:
    case CODEC_M4A:
      if (!aac_decoder.isInit())
      {
        if (!aac_decoder.allocateBuffers())
        {
          log_i("The AACDecoder could not be initialized");
          goto exit;
        }
        gfH = ESP.getFreeHeap();
        hWM = uxTaskGetStackHighWaterMark(NULL);
        log_i("AACDecoder has been initialized, free Heap: %lu bytes , free stack %lu DWORDs", (long unsigned int)gfH, (long unsigned int)hWM);
        InBuff.changeMaxBlockSize(FRAME_SIZE_AAC);
      }
      break;
    case CODEC_FLAC:
      if (!InBuff.ensureMaxBlockSize(FRAME_SIZE_FLAC))
      {
        log_e("Not enough memory for FLAC input buffer");
        goto exit;
      }
      if (!flac_decoder.allocateBuffers())
      {
        log_i("The FLACDecoder could not be initialized");
        goto exit;
      }
      gfH = ESP.getFreeHeap();
      hWM = uxTaskGetStackHighWaterMark(NULL);
      log_i("FLACDecoder has been initialized, free Heap: %lu bytes , free stack %lu DWORDs", (long unsigned int)gfH, (long unsigned int)hWM);
      break;
    case CODEC_WAV:
      if (!InBuff.ensureMaxBlockSize(FRAME_SIZE_WAV))
      {
        log_e("Not enough memory for WAV input buffer");
        goto exit;
      }
      break;
    case CODEC_OGG:  // the decoder will be determined later (vorbis, flac, opus?)
      break;
    default:
      goto exit;
      break;
  }
  return true;

exit:
  stopSong();
  return false;
}


void Audio::showCodecParams()
{
  // print Codec Parameter (mp3, aac) in audio_info()
  log_i("Channels: %u", m_channels);
  log_i("SampleRate: %lu", m_sampleRate);
  log_i("BitsPerSample: %u", m_bitsPerSample);

  if (getBitRate())
  {
    log_i("BitRate: %lu", getBitRate());
  }
  else
  {
    log_i("BitRate: N/A");
  }

  if (m_codec == CODEC_AAC)
  {
    uint8_t answ = aac_decoder.getFormat();
    if (answ < 3)
    {
      log_i("AAC HeaderFormat: %s", AAC_HEADER_FORMATS[answ]);
    }
    answ = aac_decoder.getSBR();
    if (answ > 0 && answ < 4)
    {
      log_i("Spectral band replication: %s", AAC_SBR_MODES[answ]);
    }
  }
}


int Audio::findNextSync(uint8_t* data, size_t len)
{
  // Mp3 and aac audio data are divided into frames. At the beginning of each frame there is a sync word.
  // The sync word is 0xFFF. This is followed by information about the structure of the frame.
  // Wav files have no frames
  // Return: 0 the synchronous word was found at position 0
  //         > 0 is the offset to the next sync word
  //         -1 the sync word was not found within the block with the length len

  int nextSync = 0;
  switch (m_codec)
  {
    case CODEC_WAV:
      m_f_playing = true;
      nextSync = 0;
      break;
    case CODEC_MP3:
      nextSync = mp3_decoder.findSyncWord(data, len);
      if (nextSync == -1)
        return len;  // syncword not found, search next block
      break;
    case CODEC_AAC:
      nextSync = aac_decoder.findSyncWord(data, len);
      break;
    case CODEC_M4A:
      if (!m_M4A_chConfig)
        m_M4A_chConfig = 2;  // guard
      if (!m_M4A_sampleRate)
        m_M4A_sampleRate = 44100;
      if (!m_M4A_objectType)
        m_M4A_objectType = 2;
      aac_decoder.setRawBlockParams(m_M4A_chConfig, m_M4A_sampleRate, m_M4A_objectType);
      m_f_playing = true;
      nextSync = 0;
      break;
    case CODEC_FLAC:
      nextSync = flac_decoder.findSyncWord(data, len);
      if (nextSync == -1)
        return len;  // OggS not found, search next block
      break;
  }

  if (nextSync < 0)
    log_i("syncword not found");
  else if (nextSync == 0)
    m_f_decode_ready = true;

  return nextSync;
}


void Audio::setDecoderItems()
{
  switch (m_codec)
  {
    case CODEC_MP3:
      setChannels(mp3_decoder.getChannels());
      setSampleRate(mp3_decoder.getSampRate());
      setBitsPerSample(mp3_decoder.getBitsPerSample());
      setBitrate(mp3_decoder.getBitrate());
      log_i("MPEG-%s, Layer %s",
            (mp3_decoder.getVersion() == 0) ? "1" : (mp3_decoder.getVersion() == 1) ? "2" :
                                                                                      "2.5",
            (mp3_decoder.getLayer() == 3) ? "III" : (mp3_decoder.getLayer() == 2) ? "II" :
                                                                                    "I");
      break;
    case CODEC_AAC:
    case CODEC_M4A:
      setChannels(aac_decoder.getChannels());
      setSampleRate(aac_decoder.getSampRate());
      setBitsPerSample(aac_decoder.getBitsPerSample());
      setBitrate(aac_decoder.getBitrate());
      break;
    case CODEC_FLAC:
      setChannels(flac_decoder.getChannels());
      setSampleRate(flac_decoder.getSampRate());
      setBitsPerSample(flac_decoder.getBitsPerSample());
      setBitrate(flac_decoder.getBitRate());
      if (flac_decoder.getAudioDataStart() > 0)
      {  // only flac-ogg, native flac sets audioDataStart in readFlacHeader()
        m_audioDataStart = flac_decoder.getAudioDataStart();
        if (getFileSize())
          m_audioDataSize = getFileSize() - m_audioDataStart;
      }
      break;
  }

  if (m_bitsPerSample != 8 && m_bitsPerSample != 16)
  {
    log_i("Bits per sample must be 8 or 16, found %i", m_bitsPerSample);
    stopSong();
  }

  if (getChannels() != 1 && getChannels() != 2)
  {
    log_i("Num of channels must be 1 or 2, found %i", getChannels());
    stopSong();
  }

  reconfigI2S();
  showCodecParams();
}


int Audio::sendBytes(uint8_t* data, size_t len)
{
  if (!m_f_running)
    return 0;  // guard
  if (_id3_skip_remaining)
  {
    const size_t skipped = min(static_cast<size_t>(_id3_skip_remaining), len);
    _id3_skip_remaining -= skipped;
    return skipped;
  }

  int32_t bytesLeft;
  int nextSync = 0;
  if (!m_f_playing)
  {
    f_setDecodeParamsOnce = true;
    nextSync = findNextSync(data, len);
    if (nextSync < 0)
      return len;
    else if (nextSync == 0)
      m_f_playing = true;
    else
      return nextSync;
  }
  // m_f_playing is true at this pos
  bytesLeft = len;
  m_decodeError = 0;
  int bytesDecoded = 0;

  if (m_codec == CODEC_NONE && m_playlistFormat == FORMAT_M3U8)
    return 0;  // can happen when the m3u8 playlist is loaded
  if (!m_f_decode_ready)
    return 0;  // find sync first

  switch (m_codec)
  {
    case CODEC_WAV:
      m_decodeError = 0;
      bytesLeft = 0;
      break;
    case CODEC_MP3:
      m_decodeError = mp3_decoder.decode(data, &bytesLeft, m_outBuff, 0);
      break;
    case CODEC_AAC:
      m_decodeError = aac_decoder.decode(data, &bytesLeft, m_outBuff);
      break;
    case CODEC_M4A:
      m_decodeError = aac_decoder.decode(data, &bytesLeft, m_outBuff);
      break;
    case CODEC_FLAC:
      m_decodeError = flac_decoder.decode(data, &bytesLeft, m_outBuff);
      break;
    default:
    {
      log_e("no valid codec found codec = %d", m_codec);
      stopSong();
    }
  }
  // m_decodeError - possible values are:
  //                   0: okay, no error
  //                 100: the decoder needs more data
  //                 < 0: there has been an error

  if (m_decodeError < 0)
  {  // Error, skip the frame...
    if ((m_codec == CODEC_MP3) && (m_f_chunked == true))
    {  // http://bestof80s.stream.laut.fm/best_of_80s
      // log_e("%02X %02X %02X %02X %02X %02X %02X %02X %02X", data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7]);
      if (len >= 10 && specialIndexOf(data, "ID3", 4) == 0)
      {
        const size_t id3_size = bigEndian(data + 6, 4, 7) + 10;
        log_i("ID3 tag found, skip %u bytes", static_cast<unsigned>(id3_size));
        const size_t skipped = min(id3_size, len);
        _id3_skip_remaining = id3_size - skipped;
        return skipped;
      }
    }

    printDecodeError(m_decodeError);
    m_f_playing = false;  // seek for new syncword
    return 1;             // skip one byte and seek for the next sync word
  }
  bytesDecoded = len - bytesLeft;

  if (bytesDecoded == 0 && m_decodeError == 0)
  {                       // unlikely framesize
    m_f_playing = false;  // seek for new syncword
    // we're here because there was a wrong sync word so skip one byte and seek for the next
    return 1;
  }
  // status: bytesDecoded > 0 and m_decodeError >= 0

  switch (m_codec)
  {
    case CODEC_WAV:
      if (m_bitsPerSample == 16)
      {
        memcpy(m_outBuff, data, len);  // copy len data in outbuff and set validsamples and bytesdecoded=len
        m_validSamples = len / (2 * m_channels);
      }
      else
      {
        for (size_t i = 0; i < len; ++i)
          m_outBuff[i] = static_cast<int16_t>((static_cast<int16_t>(data[i]) - 128) << 8);
        m_validSamples = len / m_channels;
      }
      break;
    case CODEC_MP3:
      m_validSamples = mp3_decoder.getOutputSamps() / m_channels;
      break;
    case CODEC_AAC:
      m_validSamples = aac_decoder.getOutputSamps() / m_channels;
      break;
    case CODEC_M4A:
      m_validSamples = aac_decoder.getOutputSamps() / m_channels;
      break;
    case CODEC_FLAC:
      if (m_decodeError == FlacDecoder::FLAC_PARSE_OGG_DONE)
        return bytesDecoded;  // nothing to play
      m_validSamples = flac_decoder.getOutputSamps() / m_channels;
      break;
  }
  if (f_setDecodeParamsOnce && m_validSamples)
  {
    f_setDecodeParamsOnce = false;
    setDecoderItems();
  }

  computeAudioTime(bytesDecoded);

  playChunk();
  return bytesDecoded;
}


void Audio::computeAudioTime(uint16_t bytesDecoderIn)
{
  if (m_dataMode != AUDIO_LOCALFILE && m_streamType != ST_WEBFILE)
    return;  // guard

  if (m_f_firstCurTimeCall)
  {  // first call
    m_f_firstCurTimeCall = false;
    audiotime_sumBytesIn = 0;
    audiotime_sumBitRate = 0;
    audiotime_counter = 0;
    audiotime_timeStamp = millis();
    audiotime_deltaBytesIn = 0;
    _need_calc_br = true;

    if (m_codec == CODEC_FLAC && flac_decoder.getAudioFileDuration())
    {
      m_audioFileDuration = flac_decoder.getAudioFileDuration();
      m_avr_bitrate = (m_audioDataSize / m_audioFileDuration) * 8;
    }
    else if (m_codec == CODEC_WAV)
    {
      m_avr_bitrate = getBitRate();
      m_audioFileDuration = m_audioDataSize / (m_sampleRate * m_channels);
      if (m_bitsPerSample == 16)
        m_audioFileDuration /= 2;
    }
  }

  audiotime_sumBytesIn += bytesDecoderIn;
  audiotime_deltaBytesIn += bytesDecoderIn;

  if (_need_calc_br && millis() - audiotime_timeStamp > 3000)
  {
    uint32_t t = millis();                       // time tracking
    uint32_t delta_t = t - audiotime_timeStamp;  //    ---"---
    audiotime_timeStamp = t;                     //    ---"---

    const uint32_t bitRate = static_cast<float>(audiotime_deltaBytesIn) * 8000.0f / delta_t;
    if (bitRate)
    {
      audiotime_sumBitRate += bitRate;
      audiotime_counter++;

      m_avr_bitrate = audiotime_sumBitRate / audiotime_counter;
      m_audioFileDuration = roundf(((float)m_audioDataSize * 8 / m_avr_bitrate));
      _need_calc_br = false;
    }

    audiotime_deltaBytesIn = 0;
  }

  if (m_avr_bitrate)
  {
    m_audioCurrentTime = (audiotime_sumBytesIn * 8) / m_avr_bitrate;

    if (m_haveNewFilePos)
    {
      uint32_t posWhithinAudioBlock = m_haveNewFilePos;
      uint32_t newTime = (float)posWhithinAudioBlock / (m_avr_bitrate / 8);
      m_audioCurrentTime = newTime;
      audiotime_sumBytesIn = posWhithinAudioBlock;
      m_haveNewFilePos = 0;
    }
  }
}


void Audio::printDecodeError(int r)
{
  const char* e;

  switch (m_codec)
  {
    case CODEC_MP3:
      switch (r)
      {
        case MP3Decoder::ERR_MP3_NONE:
          e = "NONE";
          break;
        case MP3Decoder::ERR_MP3_INDATA_UNDERFLOW:
          e = "INDATA_UNDERFLOW";
          break;
        case MP3Decoder::ERR_MP3_MAINDATA_UNDERFLOW:
          e = "MAINDATA_UNDERFLOW";
          break;
        case MP3Decoder::ERR_MP3_FREE_BITRATE_SYNC:
          e = "FREE_BITRATE_SYNC";
          break;
        case MP3Decoder::ERR_MP3_OUT_OF_MEMORY:
          e = "OUT_OF_MEMORY";
          break;
        case MP3Decoder::ERR_MP3_NULL_POINTER:
          e = "NULL_POINTER";
          break;
        case MP3Decoder::ERR_MP3_INVALID_FRAMEHEADER:
          e = "INVALID_FRAMEHEADER";
          break;
        case MP3Decoder::ERR_MP3_INVALID_SIDEINFO:
          e = "INVALID_SIDEINFO";
          break;
        case MP3Decoder::ERR_MP3_INVALID_SCALEFACT:
          e = "INVALID_SCALEFACT";
          break;
        case MP3Decoder::ERR_MP3_INVALID_HUFFCODES:
          e = "INVALID_HUFFCODES";
          break;
        case MP3Decoder::ERR_MP3_INVALID_DEQUANTIZE:
          e = "INVALID_DEQUANTIZE";
          break;
        case MP3Decoder::ERR_MP3_INVALID_IMDCT:
          e = "INVALID_IMDCT";
          break;
        case MP3Decoder::ERR_MP3_INVALID_SUBBAND:
          e = "INVALID_SUBBAND";
          break;
        default:
          e = "ERR_UNKNOWN";
      }
      log_i("MP3 decode error %d : %s", r, e);
      break;
    case CODEC_AAC:
    case CODEC_M4A:
      e = aac_decoder.getErrorMessage(abs(r));
      log_i("AAC decode error %d : %s", r, e);
      break;
    case CODEC_FLAC:
      switch (r)
      {
        case FlacDecoder::ERR_FLAC_NONE:
          e = "NONE";
          break;
        case FlacDecoder::ERR_FLAC_BLOCKSIZE_TOO_BIG:
          e = "BLOCKSIZE TOO BIG";
          break;
        case FlacDecoder::ERR_FLAC_RESERVED_BLOCKSIZE_UNSUPPORTED:
          e = "Reserved Blocksize unsupported";
          break;
        case FlacDecoder::ERR_FLAC_SYNC_CODE_NOT_FOUND:
          e = "SYNC CODE NOT FOUND";
          break;
        case FlacDecoder::ERR_FLAC_UNKNOWN_CHANNEL_ASSIGNMENT:
          e = "UNKNOWN CHANNEL ASSIGNMENT";
          break;
        case FlacDecoder::ERR_FLAC_RESERVED_CHANNEL_ASSIGNMENT:
          e = "RESERVED CHANNEL ASSIGNMENT";
          break;
        case FlacDecoder::ERR_FLAC_RESERVED_SUB_TYPE:
          e = "RESERVED SUB TYPE";
          break;
        case FlacDecoder::ERR_FLAC_PREORDER_TOO_BIG:
          e = "PREORDER TOO BIG";
          break;
        case FlacDecoder::ERR_FLAC_RESERVED_RESIDUAL_CODING:
          e = "RESERVED RESIDUAL CODING";
          break;
        case FlacDecoder::ERR_FLAC_WRONG_RICE_PARTITION_NR:
          e = "WRONG RICE PARTITION NR";
          break;
        case FlacDecoder::ERR_FLAC_BITS_PER_SAMPLE_TOO_BIG:
          e = "BITS PER SAMPLE > 16";
          break;
        case FlacDecoder::ERR_FLAC_BITS_PER_SAMPLE_UNKNOWN:
          e = "BITS PER SAMPLE UNKNOWN";
          break;
        case FlacDecoder::ERR_FLAC_DECODER_ASYNC:
          e = "DECODER ASYNCHRON";
          break;
        case FlacDecoder::ERR_FLAC_BITREADER_UNDERFLOW:
          e = "BITREADER ERROR";
          break;
        case FlacDecoder::ERR_FLAC_OUTBUFFER_TOO_SMALL:
          e = "OUTBUFFER TOO SMALL";
          break;
        default:
          e = "ERR_UNKNOWN";
      }
      log_i("FLAC decode error %d : %s", r, e);
      break;
  }
}


bool Audio::streamDetection(uint32_t bytesAvail)
{
  if (!m_lastHost)
  {
    log_e("m_lastHost is NULL");
    return false;
  }

  const uint32_t now = millis();
  if (bytesAvail)
  {
    tmr_lost = now;
    cnt_lost = 0;
  }
  if (InBuff.bufferFilled() > InBuff.getMaxBlockSize() * 2)
    return false;  // enough data available to play

  // if no audio data is received within five seconds, a new connection attempt is started.
  if (now - tmr_lost >= 1000)
  {
    cnt_lost++;
    tmr_lost = now;
    if (cnt_lost == 5)
    {  // 5s no data?
      cnt_lost = 0;
      log_i("Stream lost -> try new connection");
      m_f_reset_m3u8Codec = false;
      connecttohost(m_lastHost);
      return true;
    }
  }
  return false;
}


uint8_t Audio::determineOggCodec(uint8_t* data, uint16_t len)
{
  // if we have contentType == application/ogg; codec cn be OPUS, FLAC or VORBIS
  // let's have a look, what it is
  const uint16_t header_length = len < 6 ? len : 6;
  int idx = specialIndexOf(data, "OggS", header_length);
  if (idx != 0)
  {
    if (specialIndexOf(data, "fLaC", header_length) == 0)
      return CODEC_FLAC;
    return CODEC_NONE;
  }

  if (len <= 27)
    return CODEC_NONE;

  data += 27;
  const uint16_t payload_length = len - 27 < 40 ? len - 27 : 40;
  idx = specialIndexOf(data, "OpusHead", payload_length);
  if (idx >= 0)
  {
    return CODEC_NONE;
  }

  idx = specialIndexOf(data, "fLaC", payload_length);
  if (idx >= 0)
  {
    return CODEC_FLAC;
  }

  return CODEC_NONE;
}


uint32_t Audio::m4a_correctResumeFilePos()
{
  // In order to jump within an m4a file, the exact beginning of an aac block must be found. Since m4a cannot be
  // streamed, i.e. there is no syncword, an imprecise jump can lead to a crash.

  if (!m_stsz_position)
    return m_audioDataStart;  // guard

  uint32_t i = 0, pos = m_audioDataStart;
  const uint32_t filePtr = _fs.getPos(_audio_file);
  bool found = false;
  _fs.seekPos(_audio_file, m_stsz_position);

  while (i < m_stsz_numEntries)
  {
    i++;
    uint8_t entry[4];
    if (_fs.readFromFile(_audio_file, entry, sizeof(entry)) != sizeof(entry))
      break;

    pos += bigEndian(entry, sizeof(entry));
    if (pos >= m_resumeFilePos)
    {
      found = true;
      break;
    }
  }
  _fs.seekPos(_audio_file, filePtr);  // restore file pointer
  if (!found)
    return -1;  // not found

  return pos - m_resumeFilePos;  // return the number of bytes to jump
}


int32_t Audio::flac_correctResumeFilePos()
{
  const uint8_t* data = InBuff.getReadPtr();
  const size_t available = InBuff.getMaxAvailableBytes();
  for (size_t i = 0; i + 1 < available; ++i)
    if (data[i] == 0xff && (data[i + 1] & 0xfe) == 0xf8)
      return i;

  return -1;
}


int32_t Audio::mp3_correctResumeFilePos()
{
  uint8_t* data = InBuff.getReadPtr();
  const int32_t available = InBuff.getMaxAvailableBytes();
  int32_t offset = 0;
  while (offset <= available - 4)
  {
    const int32_t found = mp3_decoder.findSyncWord(data + offset, available - offset);
    if (found < 0)
      return -1;
    offset += found;
    const uint8_t header = data[offset + 1];
    const uint8_t version_bits = (header >> 3) & 3;
    const uint8_t version = version_bits == 0 ? MP3Decoder::MPEG25 : (version_bits == 3 ? MP3Decoder::MPEG1 : MP3Decoder::MPEG2);
    const uint8_t layer = 4 - ((header >> 1) & 3);
    const uint8_t rate_index = (data[offset + 2] >> 2) & 3;
    if (version == mp3_decoder.getVersion() && layer == mp3_decoder.getLayer() &&
        samplerateTab[version][rate_index] == m_sampleRate)
      return offset;
    ++offset;
  }
  return -1;
}

