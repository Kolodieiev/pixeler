#include "Audio.h"

#include "manager/FileManager.h"
#include "util/string_util.h"

using namespace pixeler;

static constexpr uint32_t AAC_SAMPLE_RATES[] = {
    96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350};
static constexpr size_t M4A_METADATA_VALUE_OFFSET = 19;
static constexpr size_t M4A_METADATA_MAX_VALUE_LENGTH = 254;
static const char* const M4A_METADATA_KEYS[] = {
    "nam", "ART", "alb", "too", "cmt", "wrt", "tmpo", "trkn", "day", "cpil", "aART", "gen"};
static const char* const M4A_METADATA_LABELS[] = {
    "Title", "Artist", "Album", "Encoder", "Comment", "Composer", "BPM", "Track Number",
    "Year", "Compile", "Album Artist", "Types of"};

/**
 * @brief Зчитує 32-бітне число у порядку little-endian.
 *
 * @param data Вказівник на чотири байти.
 * @return Зчитане число.
 */
static uint32_t readLittleEndian32(const uint8_t* data)
{
  return static_cast<uint32_t>(data[0]) |
      static_cast<uint32_t>(data[1]) << 8 |
      static_cast<uint32_t>(data[2]) << 16 |
      static_cast<uint32_t>(data[3]) << 24;
}

void Audio::setCoverEnabled(bool enabled)
{
  _cover_enabled = enabled;
  if (!enabled)
    clearCover();
}


const Audio::CoverImage& Audio::getCover() const
{
  return _cover;
}


void Audio::clearCover()
{
  free(const_cast<uint16_t*>(_cover.data));
  _cover = {};
  _cover_offset = 0;
  _cover_length = 0;
  _front_cover = false;
  _cover_is_png = false;
}


void Audio::readCoverHeader(const uint8_t* data, size_t available, size_t length)
{
  if (!_cover_enabled || !m_f_psramFound || _front_cover || m_dataMode != AUDIO_LOCALFILE)
    return;

  available = min(available, length);
  if (available < 6)
    return;

  size_t offset;
  size_t start;
  uint32_t type;
  if (m_codec == CODEC_FLAC)
  {
    start = flac_header_size + 3;
    type = bigEndian(data, 4);
    offset = 4;
    for (uint8_t i = 0; i < 2; ++i)
    {
      if (available - offset < 4)
        return;

      const uint32_t text_length = bigEndian(data + offset, 4);
      offset += 4;
      if (text_length > available - offset)
        return;

      offset += text_length;
    }
    if (available - offset < 20)
      return;

    offset += 20;
    if (bigEndian(data + offset - 4, 4) != length - offset)
      return;
  }
  else
  {
    start = m_audioDataStart + (id3Size - remainingHeaderBytes);
    const uint8_t encoding = data[0];
    if (encoding > 3)
      return;

    offset = 4;
    if (read_ID3version != 2)
    {
      const uint8_t* end = static_cast<const uint8_t*>(memchr(data + 1, 0, available - 1));
      if (!end)
        return;

      offset = end - data + 1;
    }
    if (offset >= available)
      return;

    type = data[offset++];
    const size_t step = encoding == 1 || encoding == 2 ? 2 : 1;
    while (available - offset >= step && (data[offset] || data[offset + step - 1]))
      offset += step;

    if (available - offset < step)
      return;

    offset += step;
  }

  if ((_cover_length && type != 3) || start > _file_size || length > _file_size - start || available - offset < 3)
    return;

  const bool png = available - offset >= 8 && memcmp(data + offset, "\x89PNG\r\n\x1a\n", 8) == 0;
  if (!png && memcmp(data + offset, "\xff\xd8\xff", 3) != 0)
    return;

  _cover_is_png = png;
  _front_cover = type == 3;
  _cover_offset = start + offset;
  _cover_length = length - offset;
}


size_t Audio::readAudioHeader(uint32_t bytes)
{
  size_t bytesReaded = 0;
  if (m_codec == CODEC_WAV)
  {
    int res = read_WAV_Header(InBuff.getReadPtr(), bytes);
    if (res >= 0)
      bytesReaded = res;
    else
    {  // error, skip header
      m_controlCounter = 100;
    }
  }
  else if (m_codec == CODEC_MP3)
  {
    int res = read_ID3_Header(InBuff.getReadPtr(), bytes);
    if (res >= 0)
      bytesReaded = res;
    else
    {  // error, skip header
      m_controlCounter = 100;
    }
  }
  else if (m_codec == CODEC_M4A)
  {
    int res = read_M4A_Header(InBuff.getReadPtr(), bytes);
    if (res >= 0)
      bytesReaded = res;
    else
    {  // error, skip header
      m_controlCounter = 100;
    }
  }
  else if (m_codec == CODEC_AAC)
  {
    // stream only, no header
    m_audioDataSize = getFileSize();
    m_controlCounter = 100;
  }
  else if (m_codec == CODEC_FLAC)
  {
    int res = read_FLAC_Header(InBuff.getReadPtr(), bytes);
    if (res >= 0)
      bytesReaded = res;
    else
    {  // error, skip header
      stopSong();
      m_controlCounter = 100;
    }
  }
  else if (m_codec == CODEC_OGG)
  {
    m_controlCounter = 100;
  }

  if (!m_f_running)
  {
    log_e("Processing stopped due to invalid audio header");
    return 0;
  }
  return bytesReaded;
}


int Audio::read_WAV_Header(uint8_t* data, size_t len)
{
  const size_t required = m_controlCounter == 5 ? 16 : (m_controlCounter <= 4 || m_controlCounter == 7 || m_controlCounter == 8 ? 4 : 0);
  if (len < required)
    return -1;

  if (m_controlCounter == 0)
  {
    m_controlCounter++;
    if ((*data != 'R') || (*(data + 1) != 'I') || (*(data + 2) != 'F') || (*(data + 3) != 'F'))
    {
      log_i("file has no RIFF tag");
      waw_header_size = 0;
      return -1;  // false;
    }
    else
    {
      waw_header_size = 4;
      return 4;  // ok
    }
  }

  if (m_controlCounter == 1)
  {
    m_controlCounter++;
    waw_cs = readLittleEndian32(data) - 8;
    waw_header_size += 4;
    return 4;  // ok
  }

  if (m_controlCounter == 2)
  {
    m_controlCounter++;
    if ((*data != 'W') || (*(data + 1) != 'A') || (*(data + 2) != 'V') || (*(data + 3) != 'E'))
    {
      log_i("format tag is not WAVE");
      return -1;  // false;
    }
    else
    {
      waw_header_size += 4;
      return 4;
    }
  }

  if (m_controlCounter == 3)
  {
    if ((*data == 'f') && (*(data + 1) == 'm') && (*(data + 2) == 't'))
    {
      m_controlCounter++;
      waw_header_size += 4;
      return 4;
    }
    else
    {
      waw_header_size += 4;
      return 4;
    }
  }

  if (m_controlCounter == 4)
  {
    m_controlCounter++;
    waw_cs = (uint32_t)(*data + (*(data + 1) << 8));
    if (waw_cs < 16 || waw_cs > 40)
      return -1;            // false, something going wrong
    waw_bts = waw_cs - 16;  // bytes to skip if fmt chunk is >16
    waw_header_size += 4;
    return 4;
  }

  if (m_controlCounter == 5)
  {
    m_controlCounter++;
    uint16_t fc = (uint16_t)(*(data + 0) + (*(data + 1) << 8));     // Format code
    uint16_t nic = (uint16_t)(*(data + 2) + (*(data + 3) << 8));    // Number of interleaved channels
    uint32_t sr = readLittleEndian32(data + 4);                     // Samplerate
    uint32_t dr = readLittleEndian32(data + 8);                     // Datarate
    uint16_t dbs = (uint16_t)(*(data + 12) + (*(data + 13) << 8));  // Data block size
    uint16_t bps = (uint16_t)(*(data + 14) + (*(data + 15) << 8));  // Bits per sample

    log_i("FormatCode: %u", fc);
    // log_i("Channel: %u", nic);
    // log_i("SampleRate: %u", sr);
    log_i("DataRate: %lu", (long unsigned int)dr);
    log_i("DataBlockSize: %u", dbs);
    log_i("BitsPerSample: %u", bps);

    if ((bps != 8) && (bps != 16))
    {
      log_i("BitsPerSample is %u,  must be 8 or 16", bps);
      stopSong();
      return -1;
    }
    if ((nic != 1) && (nic != 2))
    {
      log_i("num channels is %u,  must be 1 or 2", nic);
      stopSong();
      return -1;
    }
    if (fc != 1)
    {
      log_i("format code is not 1 (PCM)");
      stopSong();
      return -1;  // false;
    }
    setBitsPerSample(bps);
    setChannels(nic);
    setSampleRate(sr);
    setBitrate(nic * sr * bps);
    //    log_i("BitRate: %u", m_bitRate);
    waw_header_size += 16;
    return 16;  // ok
  }

  if (m_controlCounter == 6)
  {
    if (len < waw_bts)
      return -1;

    m_controlCounter++;
    waw_header_size += waw_bts;
    return waw_bts;  // skip to data
  }

  if (m_controlCounter == 7)
  {
    if ((*(data + 0) == 'd') && (*(data + 1) == 'a') && (*(data + 2) == 't') && (*(data + 3) == 'a'))
    {
      m_controlCounter++;
      //    delay(30);
      waw_header_size += 4;
      return 4;
    }
    else
    {
      waw_header_size++;
      return 1;
    }
  }

  if (m_controlCounter == 8)
  {
    m_controlCounter++;
    size_t cs = readLittleEndian32(data);  // read chunkSize
    waw_header_size += 4;
    if (m_dataMode == AUDIO_LOCALFILE)
      m_contentlength = getFileSize();
    if (cs)
    {
      m_audioDataSize = cs;
    }
    else
    {  // sometimes there is nothing here
      if (m_dataMode == AUDIO_LOCALFILE)
        m_audioDataSize = getFileSize() - waw_header_size;
      if (m_streamType == ST_WEBFILE)
        m_audioDataSize = m_contentlength - waw_header_size;
    }
    log_i("Audio-Length: %u", m_audioDataSize);
    return 4;
  }
  m_controlCounter = 100;  // header succesfully read
  m_audioDataStart = waw_header_size;
  return 0;
}


int Audio::read_FLAC_Header(uint8_t* data, size_t len)
{
  if (flac_retvalue)
  {
    if (flac_retvalue > len)
    {  // if returnvalue > bufferfillsize
      if (len > InBuff.getMaxBlockSize())
        len = InBuff.getMaxBlockSize();
      flac_retvalue -= len;  // and wait for more bufferdata
      return len;
    }
    else
    {
      size_t tmp = flac_retvalue;
      flac_retvalue = 0;
      return tmp;
    }
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_BEGIN)
  {  // init
    flac_header_size = 0;
    flac_retvalue = 0;
    m_audioDataStart = 0;
    f_lastMetaBlock = false;
    m_controlCounter = FLAC_MAGIC;
    if (m_dataMode == AUDIO_LOCALFILE)
    {
      m_contentlength = getFileSize();
      log_i("Content-Length: %lu", (long unsigned int)m_contentlength);
    }
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_MAGIC)
  { /* check MAGIC STRING */
    if (len < 4)
      return -1;

    if (memcmp(data, "OggS", 4) == 0)
    {  // is ogg
      flac_header_size = 0;
      flac_retvalue = 0;
      m_controlCounter = FLAC_OKAY;
      return 0;
    }
    if (memcmp(data, "fLaC", 4) != 0)
    {
      log_e("Magic String 'fLaC' not found in header");
      stopSong();
      return -1;
    }
    m_controlCounter = FLAC_MBH;  // METADATA_BLOCK_HEADER
    flac_header_size = 4;
    flac_retvalue = 4;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_MBH)
  { /* METADATA_BLOCK_HEADER */
    if (!len)
      return -1;

    uint8_t blockType = *data;
    if (!f_lastMetaBlock)
    {
      if (blockType & 128)
      {
        f_lastMetaBlock = true;
      }
      blockType &= 127;
      if (blockType == 0)
        m_controlCounter = FLAC_SINFO;
      if (blockType == 1)
        m_controlCounter = FLAC_PADDING;
      if (blockType == 2)
        m_controlCounter = FLAC_APP;
      if (blockType == 3)
        m_controlCounter = FLAC_SEEK;
      if (blockType == 4)
        m_controlCounter = FLAC_VORBIS;
      if (blockType == 5)
        m_controlCounter = FLAC_CUESHEET;
      if (blockType == 6)
        m_controlCounter = FLAC_PICTURE;
      flac_header_size += 1;
      flac_retvalue = 1;
      return 0;
    }
    m_controlCounter = FLAC_OKAY;
    m_audioDataStart = flac_header_size;
    m_audioDataSize = m_contentlength - m_audioDataStart;
    flac_decoder.setRawBlockParams(m_flacNumChannels, m_flacSampleRate, m_flacBitsPerSample, m_flacTotalSamplesInStream, m_audioDataSize);

    log_i("Audio-Length: %u", m_audioDataSize);
    flac_retvalue = 0;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_SINFO)
  { /* Stream info block */
    if (len < 21)
      return -1;

    size_t l = bigEndian(data, 3);
    delay(2);
    const uint16_t flac_max_block_size = bigEndian(data + 5, 2);
    log_i("FLAC maxBlockSize: %u", flac_max_block_size);
    delay(2);
    m_flacMaxFrameSize = bigEndian(data + 10, 3);
    if (m_flacMaxFrameSize)
    {
      log_i("FLAC maxFrameSize: %u", m_flacMaxFrameSize);
    }
    else
    {
      log_i("FLAC maxFrameSize: N/A");
    }
    if (m_flacMaxFrameSize > InBuff.getMaxBlockSize())
    {
      log_e("FLAC maxFrameSize too large!");
      stopSong();
      return -1;
    }
    delay(2);
    uint32_t nextval = bigEndian(data + 13, 3);
    m_flacSampleRate = nextval >> 4;
    log_i("FLAC sampleRate: %lu", (long unsigned int)m_flacSampleRate);
    delay(2);
    m_flacNumChannels = ((nextval & 0x06) >> 1) + 1;
    log_i("FLAC numChannels: %u", m_flacNumChannels);
    delay(2);
    uint8_t bps = (nextval & 0x01) << 4;
    bps += (*(data + 16) >> 4) + 1;
    m_flacBitsPerSample = bps;
    if ((bps != 8) && (bps != 16))
    {
      log_e("bits per sample must be 8 or 16, is %i", bps);
      stopSong();
      return -1;
    }
    log_i("FLAC bitsPerSample: %u", m_flacBitsPerSample);
    m_flacTotalSamplesInStream = bigEndian(data + 17, 4);
    if (m_flacTotalSamplesInStream)
    {
      log_i("total samples in stream: %lu", (long unsigned int)m_flacTotalSamplesInStream);
    }
    else
    {
      log_i("total samples in stream: N/A");
    }
    if (m_flacSampleRate && m_flacTotalSamplesInStream)
    {
      log_i("audio file duration: %lu seconds", (long unsigned int)m_flacTotalSamplesInStream / (long unsigned int)m_flacSampleRate);
    }
    m_controlCounter = FLAC_MBH;  // METADATA_BLOCK_HEADER
    flac_retvalue = l + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_PADDING)
  { /* PADDING */
    if (len < 3)
      return -1;

    size_t l = bigEndian(data, 3);
    m_controlCounter = FLAC_MBH;
    flac_retvalue = l + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_APP)
  { /* APPLICATION */
    if (len < 3)
      return -1;

    size_t l = bigEndian(data, 3);
    m_controlCounter = FLAC_MBH;
    flac_retvalue = l + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_SEEK)
  { /* SEEKTABLE */
    if (len < 3)
      return -1;

    size_t l = bigEndian(data, 3);
    m_controlCounter = FLAC_MBH;
    flac_retvalue = l + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_VORBIS)
  { /* VORBIS COMMENT */  // field names
    if (len < 3)
      return -1;

    const size_t vendorLength = bigEndian(data, 3);
    const size_t available = min(len, vendorLength + 3);
    size_t idx = 3;
    auto read_length = [&data, &idx, available](uint32_t& value)
    {
      if (available - idx < 4)
        return false;

      value = readLittleEndian32(data + idx);
      idx += 4;
      return true;
    };
    uint32_t vendor_string_length = 0;
    uint32_t comment_count = 0;
    if (read_length(vendor_string_length) && vendor_string_length <= available - idx)
    {
      const size_t copy_length = min(vendor_string_length, 495u);
      strcpy(m_chbuf, "VENDOR_STRING: ");
      memcpy(m_chbuf + 15, data + idx, copy_length);
      m_chbuf[15 + copy_length] = '\0';
      idx += vendor_string_length;
      if (read_length(comment_count))
      {
        for (uint32_t i = 0; i < comment_count; ++i)
        {
          uint32_t comment_length = 0;
          if (!read_length(comment_length) || comment_length > available - idx)
            break;

          if (comment_length < 512)
          {
            memcpy(m_chbuf, data + idx, comment_length);
            m_chbuf[comment_length] = '\0';
          }
          idx += comment_length;
        }
      }
    }
    m_controlCounter = FLAC_MBH;
    flac_retvalue = vendorLength + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_CUESHEET)
  { /* CUESHEET */
    if (len < 3)
      return -1;

    size_t l = bigEndian(data, 3);
    m_controlCounter = FLAC_MBH;
    flac_retvalue = l + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == FLAC_PICTURE)
  { /* PICTURE */
    if (len < 3)
      return -1;

    const uint32_t picture_length = bigEndian(data, 3);
    readCoverHeader(data + 3, len - 3, picture_length);
    m_controlCounter = FLAC_MBH;
    flac_retvalue = picture_length + 3;
    flac_header_size += flac_retvalue;
    return 0;
  }
  return 0;
}


int Audio::read_ID3_Header(uint8_t* data, size_t len)
{
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 0)
  { /* read ID3 tag and ID3 header size */
    if (len < 10)
      return -1;

    if (m_dataMode == AUDIO_LOCALFILE)
    {
      read_ID3version = 0;
      m_contentlength = getFileSize();
      log_i("Content-Length: %lu", (long unsigned int)m_contentlength);
    }
    m_controlCounter++;
    remainingHeaderBytes = 0;
    readid3_ehsz = 0;
    if (specialIndexOf(data, "ID3", 4) != 0)
    {  // ID3 not found
      if (!m_f_m3u8data)
      {
        log_i("file has no ID3 tag, skip metadata");
      }
      m_audioDataSize = m_contentlength;
      if (!m_f_m3u8data)
        log_i("Audio-Length: %u", m_audioDataSize);
      return -1;  // error, no ID3 signature found
    }
    read_ID3version = *(data + 3);
    switch (read_ID3version)
    {
      case 2:
        m_f_exthdr = false;
        break;
      case 3:
      case 4:
        m_f_exthdr = (*(data + 5) & 0x40);  // bit6 extended header
        break;
    };
    id3Size = bigEndian(data + 6, 4, 7);  //  ID3v2 size  4 * %0xxxxxxx (shift left seven times!!)
    id3Size += 10;

    // Every read from now may be unsync'd
    if (!m_f_m3u8data)
      log_i("ID3 framesSize: %i", id3Size);
    if (!m_f_m3u8data)
      log_i("ID3 version: 2.%i", read_ID3version);

    if (read_ID3version == 2)
    {
      m_controlCounter = 10;
    }
    remainingHeaderBytes = id3Size;
    remainingHeaderBytes -= 10;

    return 10;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 1)
  {  // compute extended header size if exists
    m_controlCounter++;
    if (m_f_exthdr)
    {
      if (len < 4 || remainingHeaderBytes < 4)
        return -1;

      log_i("ID3 extended header");
      readid3_ehsz = bigEndian(data, 4, read_ID3version == 4 ? 7 : 8);
      if (readid3_ehsz < 4 || static_cast<size_t>(readid3_ehsz) > remainingHeaderBytes)
        return -1;

      remainingHeaderBytes -= 4;
      if (read_ID3version == 4)
        readid3_ehsz -= 4;
      if (readid3_ehsz > remainingHeaderBytes)
        return -1;

      return 4;
    }
    else
    {
      if (!m_f_m3u8data)
        log_i("ID3 normal frames");
      return 0;
    }
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 2)
  {  // skip extended header if exists
    if (readid3_ehsz > len)
    {
      readid3_ehsz -= len;
      remainingHeaderBytes -= len;
      return len;
    }  // Throw it away
    else
    {
      m_controlCounter++;
      remainingHeaderBytes -= readid3_ehsz;
      return readid3_ehsz;
    }  // Throw it away
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 3)
  {  // read a ID3 frame, get the tag
    if (remainingHeaderBytes == 0)
    {
      m_controlCounter = 99;
      return 0;
    }
    if (remainingHeaderBytes < 4)
    {
      m_controlCounter = 98;
      return 0;
    }
    if (len < 4)
      return -1;

    m_controlCounter++;
    memcpy(readid3_tag, data, 4);
    remainingHeaderBytes -= 4;
    if (!readid3_tag[0])
      m_controlCounter = 98;

    return 4;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 4)
  {  // get the frame size
    if (len < 6 || remainingHeaderBytes < 6)
      return -1;

    // Skip frames requiring transformations such as decompression or decryption.
    m_controlCounter = data[5] ? 5 : 6;
    read_framesize = bigEndian(data, 4, read_ID3version == 4 ? 7 : 8);
    remainingHeaderBytes -= 6;
    if (read_framesize > remainingHeaderBytes)
      return -1;

    return 6;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 5)
  {  // If the frame is larger than 512 bytes, skip the rest
    if (read_framesize > len)
    {
      read_framesize -= len;
      remainingHeaderBytes -= len;
      return len;
    }
    else
    {
      m_controlCounter = read_ID3version == 2 ? 10 : 3;
      remainingHeaderBytes -= read_framesize;
      return read_framesize;
    }
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 6)
  {  // Read the value
    if (!len)
      return 0;

    m_controlCounter = 5;                // only read 256 bytes
    uint8_t encodingByte = *(data + 0);  // ID3v2 Text-Encoding-Byte
    // $00 – ISO-8859-1 (LATIN-1, Identical to ASCII for values smaller than 0x80).
    // $01 – UCS-2 encoded Unicode with BOM (Byte Order Mark), in ID3v2.2 and ID3v2.3.
    // $02 – UTF-16BE encoded Unicode without BOM (Byte Order Mark) , in ID3v2.4.
    // $03 – UTF-8 encoded Unicode, in ID3v2.4.

    if (startsWith(readid3_tag, "APIC"))
    {
      readCoverHeader(data, len, read_framesize);
      return 0;
    }

    if (startsWith(readid3_tag, "SYLT") || startsWith(readid3_tag, "TXXX") || startsWith(readid3_tag, "USLT"))
    {
      // any lyrics embedded in file, passing it to external function
      return 0;
    }

    if (read_framesize == 0)
      return 0;
    size_t fs = read_framesize;
    if (fs >= m_ibuffSize - 1)
      fs = m_ibuffSize - 1;
    if (fs > len)
      fs = len;

    uint16_t dataLength = fs - 1;
    for (int i = 0; i < dataLength; i++)
    {
      m_ibuff[i] = *(data + i + 1);
    }  // without encodingByte
    m_ibuff[dataLength] = 0;
    read_framesize -= fs;
    remainingHeaderBytes -= fs;
    m_ibuff[fs] = 0;

    if (encodingByte == 0)
    {  // latin
      latinToUTF8(m_ibuff, m_ibuffSize, false);
    }

    return fs;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  // --- section V2.2 only , greater Vers above ----
  // see https://mutagen-specs.readthedocs.io/en/latest/id3/id3v2.2.html
  if (m_controlCounter == 10)
  {  // frames in V2.2, 3bytes identifier, 3bytes size descriptor

    if (remainingHeaderBytes < 6 || (len && !data[0]))
    {
      m_controlCounter = 98;
      return 0;
    }

    if (len < 6)
      return -1;

    remainingHeaderBytes -= 6;
    read_framesize = bigEndian(data + 3, 3);
    if (read_framesize > remainingHeaderBytes)
      return -1;

    if (memcmp(data, "PIC", 3) == 0)
      readCoverHeader(data + 6, len - 6, read_framesize);

    m_controlCounter = 5;
    return 6;
  }
  // -- end section V2.2 -----------

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 98)
  {  // skip all ID3 metadata (mostly spaces)
    if (remainingHeaderBytes > len)
    {
      remainingHeaderBytes -= len;
      return len;
    }  // Throw it away
    else
    {
      m_controlCounter = 99;
      return remainingHeaderBytes;
    }  // Throw it away
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == 99)
  {  //  exist another ID3tag?
    if (len < 3)
      return -1;

    m_audioDataStart += id3Size;
    if ((*(data + 0) == 'I') && (*(data + 1) == 'D') && (*(data + 2) == '3'))
    {
      m_controlCounter = 0;
      totalId3Size += id3Size;
      return 0;
    }
    else
    {
      m_controlCounter = 100;  // ok
      m_audioDataSize = m_contentlength - m_audioDataStart;
      if (!m_f_m3u8data)
        log_i("Audio-Length: %u", m_audioDataSize);
      totalId3Size = 0;
      return 0;
    }
  }
  return 0;
}


bool Audio::readID3V1Tag()
{
  // this is an V1.x id3tag after an audio block, ID3 v1 tags are ASCII
  // Version 1.x is a fixed size at the end of the file (128 bytes) after a <TAG> keyword.
  if (m_codec != CODEC_MP3)
    return false;
  if (InBuff.bufferFilled() == 128 && startsWith((const char*)InBuff.getReadPtr(), "TAG"))
  {  // maybe a V1.x TAG
    char title[31];
    memcpy(title, InBuff.getReadPtr() + 3 + 0, 30);
    title[30] = '\0';
    latinToUTF8(title, sizeof(title));
    char artist[31];
    memcpy(artist, InBuff.getReadPtr() + 3 + 30, 30);
    artist[30] = '\0';
    latinToUTF8(artist, sizeof(artist));
    char album[31];
    memcpy(album, InBuff.getReadPtr() + 3 + 60, 30);
    album[30] = '\0';
    latinToUTF8(album, sizeof(album));
    char year[5];
    memcpy(year, InBuff.getReadPtr() + 3 + 90, 4);
    year[4] = '\0';
    latinToUTF8(year, sizeof(year));
    char comment[31];
    memcpy(comment, InBuff.getReadPtr() + 3 + 94, 30);
    comment[30] = '\0';
    latinToUTF8(comment, sizeof(comment));
    uint8_t zeroByte = *(InBuff.getReadPtr() + 125);
    uint8_t track = *(InBuff.getReadPtr() + 126);
    uint8_t genre = *(InBuff.getReadPtr() + 127);
    if (zeroByte)
    {
      log_i("ID3 version: 1");
    }  //[2]
    else
    {
      log_i("ID3 Version 1.1");
    }
    if (strlen(title))
    {
      sprintf(m_chbuf, "Title: %s", title);
    }
    if (strlen(artist))
    {
      sprintf(m_chbuf, "Artist: %s", artist);
    }
    if (strlen(album))
    {
      sprintf(m_chbuf, "Album: %s", album);
    }
    if (strlen(year))
    {
      sprintf(m_chbuf, "Year: %s", year);
    }
    if (strlen(comment))
    {
      sprintf(m_chbuf, "Comment: %s", comment);
    }
    if (zeroByte == 0)
    {
      sprintf(m_chbuf, "Track Number: %d", track);
    }
    if (genre < 192)
    {
      sprintf(m_chbuf, "Genre: %d", genre);
    }  //[1]
    return true;
  }
  if (InBuff.bufferFilled() == 227 && startsWith((const char*)InBuff.getReadPtr(), "TAG+"))
  {  // ID3V1EnhancedTAG
    log_i("ID3 version: 1 - Enhanced TAG");
    char title[61];
    memcpy(title, InBuff.getReadPtr() + 4 + 0, 60);
    title[60] = '\0';
    latinToUTF8(title, sizeof(title));
    char artist[61];
    memcpy(artist, InBuff.getReadPtr() + 4 + 60, 60);
    artist[60] = '\0';
    latinToUTF8(artist, sizeof(artist));
    char album[61];
    memcpy(album, InBuff.getReadPtr() + 4 + 120, 60);
    album[60] = '\0';
    latinToUTF8(album, sizeof(album));
    // one byte "speed" 0=unset, 1=slow, 2= medium, 3=fast, 4=hardcore
    char genre[31];
    memcpy(genre, InBuff.getReadPtr() + 5 + 180, 30);
    genre[30] = '\0';
    latinToUTF8(genre, sizeof(genre));
    // six bytes "start-time", the start of the music as mmm:ss
    // six bytes "end-time",   the end of the music as mmm:ss
    if (strlen(title))
    {
      sprintf(m_chbuf, "Title: %s", title);
    }
    if (strlen(artist))
    {
      sprintf(m_chbuf, "Artist: %s", artist);
    }
    if (strlen(album))
    {
      sprintf(m_chbuf, "Album: %s", album);
    }
    if (strlen(genre))
    {
      sprintf(m_chbuf, "Genre: %s", genre);
    }
    return true;
  }
  return false;
  // [1] https://en.wikipedia.org/wiki/List_of_ID3v1_Genres
  // [2] https://en.wikipedia.org/wiki/ID3#ID3v1_and_ID3v1.1[5]
}


int Audio::read_M4A_Header(uint8_t* data, size_t len)
{
  // Lambda function for Variant length determination
  auto parse_variant_length = [data, len](uint8_t*& ptr)
  {
    while (ptr < data + len)
    {
      if (!(*ptr++ & 0x80))
        return true;
    }
    return false;
  };

  if (m_controlCounter == M4A_BEGIN)
    m4a_retvalue = 0;
  if (m4a_retvalue)
  {
    if (len > InBuff.getMaxBlockSize())
      len = InBuff.getMaxBlockSize();
    if (m4a_retvalue > len)
    {                       // if returnvalue > bufferfillsize
      m4a_retvalue -= len;  // and wait for more bufferdata
      return len;
    }
    else
    {
      size_t tmp = m4a_retvalue;
      m4a_retvalue = 0;
      return tmp;
    }
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_BEGIN)
  {  // init
    m4a_headerSize = 0;
    m4a_retvalue = 0;
    m4a_atomsize = 0;
    m_controlCounter = M4A_FTYP;
    return 0;
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_FTYP)
  { /* check_m4a_file */
    if (len < 12)
      return -1;

    m4a_atomsize = bigEndian(data, 4);  // length of first atom
    if (m4a_atomsize < 8 || specialIndexOf(data, "ftyp", min(len, static_cast<size_t>(10))) != 4)
    {
      log_e("atom 'ftyp' not found in header");
      stopSong();
      return -1;
    }
    const size_t probe_length = min(len, static_cast<size_t>(20));
    int m4a = specialIndexOf(data, "M4A ", probe_length);
    int isom = specialIndexOf(data, "isom", probe_length);
    int mp42 = specialIndexOf(data, "mp42", probe_length);

    if ((m4a != 8) && (isom != 8) && (mp42 != 8))
    {
      log_e("subtype 'MA4 ', 'isom' or 'mp42' expected, but found '%.4s'", (const char*)data + 8);
      stopSong();
      return -1;
    }

    m_controlCounter = M4A_CHK;
    m4a_retvalue = m4a_atomsize;
    m4a_headerSize = m4a_atomsize;
    return 0;
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_CHK)
  { /* check  Tag */
    if (len < 8)
      return -1;

    m4a_atomsize = bigEndian(data, 4);  // length of this atom
    const size_t probe_length = min(len, static_cast<size_t>(10));
    if (specialIndexOf(data, "moov", probe_length) == 4)
    {
      m_controlCounter = M4A_MOOV;
      return 0;
    }
    else if (specialIndexOf(data, "free", probe_length) == 4)
    {
      if (m4a_atomsize < 8)
        return -1;

      m4a_retvalue = m4a_atomsize;
      m4a_headerSize += m4a_atomsize;
      return 0;
    }
    else if (specialIndexOf(data, "mdat", probe_length) == 4)
    {
      m_controlCounter = M4A_MDAT;
      return 0;
    }
    else
    {
      if (m4a_atomsize < 8)
        return -1;

      char atomName[5] = {0};
      atomName[0] = *data;
      atomName[1] = *(data + 1);
      atomName[2] = *(data + 2);
      atomName[3] = *(data + 3);
      atomName[4] = 0;

      log_i("atom %s found", atomName);

      m4a_retvalue = m4a_atomsize;
      m4a_headerSize += m4a_atomsize;
      return 0;
    }
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_MOOV)
  {  // moov
    // we are looking for track and ilst
    if (specialIndexOf(data, "trak", len) > 0)
    {
      int offset = specialIndexOf(data, "trak", len);
      if (static_cast<size_t>(offset) > m4a_atomsize)
        return -1;

      m4a_retvalue = offset;
      m4a_atomsize -= offset;
      m4a_headerSize += offset;
      m_controlCounter = M4A_TRAK;
      return 0;
    }
    if (specialIndexOf(data, "ilst", len) > 0)
    {
      int offset = specialIndexOf(data, "ilst", len);
      if (static_cast<size_t>(offset) > m4a_atomsize)
        return -1;

      m4a_retvalue = offset;
      m4a_atomsize -= offset;
      m4a_headerSize += offset;
      m_controlCounter = M4A_ILST;
      return 0;
    }
    m_controlCounter = M4A_CHK;
    m4a_headerSize += m4a_atomsize;
    m4a_retvalue = m4a_atomsize;
    return 0;
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_TRAK)
  {  // trak
    if (specialIndexOf(data, "esds", len) > 0)
    {
      int esds = specialIndexOf(data, "esds", len);  // Packaging/Encapsulation And Setup Data
      if (len - esds < 9)
        return -1;

      uint8_t* pos = data + esds;
      pos += 8;  // skip header

      pos++;
      if (!parse_variant_length(pos) || data + len - pos < 4)
        return -1;

      pos += 3;  // skip ES Descriptor data

      pos++;  // skip tag

      if (!parse_variant_length(pos) || data + len - pos < 14)
        return -1;

      uint8_t object_type_indication = pos[0];

      if (object_type_indication == (uint8_t)0x40)
      {
        log_i("AudioType: MPEG4 / Audio");
      }  // ObjectTypeIndication
      else if (object_type_indication == (uint8_t)0x66)
      {
        log_i("AudioType: MPEG2 / Audio");
      }
      else if (object_type_indication == (uint8_t)0x69)
      {
        log_i("AudioType: MPEG2 / Audio Part 3");
      }  // Backward Compatible Audio
      else if (object_type_indication == (uint8_t)0x6B)
      {
        log_i("AudioType: MPEG1 / Audio");
      }
      else
      {
        log_i("unknown Audio Type %x", object_type_indication);
      }

      ++pos;
      uint8_t streamType = *pos >> 2;  // The upper 6 Bits are the StreamType
      if (streamType != 0x05)
      {
        log_e("Streamtype is not audio!");
      }
      pos += 4;                            // ST + BufferSizeDB.
      uint32_t maxBr = bigEndian(pos, 4);  // max bitrate
      pos += 4;
      log_i("max bitrate: %lu", (long unsigned int)maxBr);

      uint32_t avrBr = bigEndian(pos, 4);  // avg bitrate
      pos += 4;
      log_i("avg bitrate: %lu", (long unsigned int)avrBr);

      pos++;
      if (!parse_variant_length(pos) || data + len - pos < 2)
        return -1;

      uint16_t ASC = bigEndian(pos, 2);

      uint8_t objectType = ASC >> 11;  // first 5 bits

      if (objectType == 1)
      {
        log_i("AudioObjectType: AAC Main");
      }  // Audio Object Types
      else if (objectType == 2)
      {
        log_i("AudioObjectType: AAC Low Complexity");
      }
      else if (objectType == 3)
      {
        log_i("AudioObjectType: AAC Scalable Sample Rate");
      }
      else if (objectType == 4)
      {
        log_i("AudioObjectType: AAC Long Term Prediction");
      }
      else if (objectType == 5)
      {
        log_i("AudioObjectType: AAC Spectral Band Replication");
      }
      else if (objectType == 6)
      {
        log_i("AudioObjectType: AAC Scalable");
      }
      else
      {
        log_i("unknown ObjectType %x, stop", objectType);
        stopSong();
      }
      if (objectType < 7)
        m_M4A_objectType = objectType;

      uint8_t sRate = (ASC & 0x0600) >> 7;  // next 4 bits Sampling Frequencies
      log_i("Sampling Frequency: %lu", (long unsigned int)AAC_SAMPLE_RATES[sRate]);

      uint8_t chConfig = (ASC & 0x78) >> 3;  // next 4 bits
      if (chConfig == 0)
        log_i("Channel Configurations: AOT Specifc Config");
      if (chConfig == 1)
        log_i("Channel Configurations: front-center");
      if (chConfig == 2)
        log_i("Channel Configurations: front-left, front-right");
      if (chConfig > 2)
      {
        log_e("Channel Configurations with more than 2 channels is not allowed, stop!");
        stopSong();
      }
      if (chConfig < 3)
        m_M4A_chConfig = chConfig;

      uint8_t frameLengthFlag = (ASC & 0x04);
      if (frameLengthFlag == 0)
        log_i("AAC FrameLength: 1024 bytes");
      if (frameLengthFlag == 1)
        log_i("AAC FrameLength: 960 bytes");
    }
    const int mp4a = specialIndexOf(data, "mp4a", len);
    if (mp4a > 0 && len - mp4a >= 30)
    {
      const int offset = mp4a;
      int channel = bigEndian(data + offset + 20, 2);  // audio parameter must be set before starting
      int bps = bigEndian(data + offset + 22, 2);      // the aac decoder. There are RAW blocks only in m4a
      int srate = bigEndian(data + offset + 26, 4);    //
      setBitsPerSample(bps);
      setChannels(channel);
      if (!m_M4A_chConfig)
        m_M4A_chConfig = channel;
      setSampleRate(srate);
      m_M4A_sampleRate = srate;
      setBitrate(bps * channel * srate);
      log_i("ch; %i, bps: %i, sr: %i", channel, bps, srate);
    }
    m_controlCounter = M4A_MOOV;
    return 0;
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if (m_controlCounter == M4A_ILST)
  {  // ilst
    // If it's a local file, the metadata has already been read, even if it comes after the audio block.
    // In the event that they are in front of the audio block in a web stream, read them now
    if (!m_f_m4aID3dataAreRead)
      readM4aMetadata(data, len, true);

    m_controlCounter = M4A_MOOV;
    return 0;
  }
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  uint8_t extLen = 0;
  if (m_controlCounter == M4A_MDAT)
  {  // mdat
    if (len < 8)
      return -1;

    m_audioDataSize = bigEndian(data, 4);  // length of this atom

    // Extended Size
    // 00 00 00 01 6D 64 61 74 00 00 00 00 00 00 16 64
    //        0001  m  d  a  t                    5732

    if (m_audioDataSize == 1)
    {  // Extended Size
      if (len < 16)
        return -1;

      m_audioDataSize = bigEndian(data + 8, 8);
      if (m_audioDataSize < 16)
        return -1;

      m_audioDataSize -= 16;
      extLen = 8;
    }
    else if (m_audioDataSize >= 8)
      m_audioDataSize -= 8;
    else
      return -1;
    log_i("Audio-Length: %i", m_audioDataSize);
    m4a_retvalue = 8 + extLen;
    m4a_headerSize += 8 + extLen;
    m_controlCounter = M4A_AMRDY;  // last step before starting the audio
    return 0;
  }

  if (m_controlCounter == M4A_AMRDY)
  {  // almost ready
    m_audioDataStart = m4a_headerSize;
    if (m_dataMode == AUDIO_LOCALFILE)
    {
      m_contentlength = m4a_headerSize + m_audioDataSize;  // after this mdat atom there may be other atoms
      log_i("Content-Length: %lu", (long unsigned int)m_contentlength);
    }

    m_controlCounter = M4A_OKAY;  // that's all
    return 0;
  }
  // this section should never be reached
  log_e("error");
  return 0;
}


uint32_t Audio::find_m4a_atom(uint32_t fileSize, const char* atomName, uint32_t& end, uint32_t depth)
{
  if (depth > 12)
    return 0;

  size_t f_pos = _fs.getPos(_audio_file);

  while (f_pos < fileSize)
  {
    uint32_t atomStart = f_pos;  // Position of the current atom

    uint32_t atomSize{0};
    uint32_t header_size = 8;

    char atomType[5] = {0};
    if (fileSize - f_pos < 8 || _fs.readFromFile(_audio_file, &atomSize, sizeof(atomSize)) != sizeof(atomSize))
      return 0;

    if (!atomSize)
    {
      if (fileSize - f_pos < 12 || _fs.readFromFile(_audio_file, &atomSize, sizeof(atomSize)) != sizeof(atomSize))
        return 0;
      header_size += 4;
    }

    if (_fs.readFromFile(_audio_file, atomType, sizeof(atomSize)) != sizeof(atomSize))
      return 0;

    atomSize = bswap32(atomSize);  // Convert atom size from big-endian to little-endian
    if (atomSize == 1)
    {  // If the atom has a size of 1, an 'Extended Size' is used
      uint64_t extendedSize{0};
      header_size += sizeof(extendedSize);
      if (fileSize - f_pos < header_size || _fs.readFromFile(_audio_file, &extendedSize, sizeof(extendedSize)) != sizeof(extendedSize))
        return 0;

      extendedSize = bswap64(extendedSize);
      if (extendedSize < header_size || extendedSize > fileSize - f_pos)
        return 0;

      atomSize = static_cast<uint32_t>(extendedSize);
    }
    if (atomSize < header_size || atomSize > fileSize - f_pos)
      return 0;

    if (strncmp(atomType, atomName, 4) == 0)
    {
      end = atomStart + atomSize;
      return atomStart;
    }

    // If the atom is a container, read the atoms contained in it recursively
    if (strncmp(atomType, "moov", 4) == 0 || strncmp(atomType, "trak", 4) == 0 ||
        strncmp(atomType, "mdia", 4) == 0 || strncmp(atomType, "minf", 4) == 0 ||
        strncmp(atomType, "stbl", 4) == 0 || strncmp(atomType, "meta", 4) == 0 ||
        strncmp(atomType, "udta", 4) == 0)
    {
      // The meta FullBox has four version/flags bytes before its child atoms.
      if (strncmp(atomType, "meta", 4) == 0 &&
          (atomSize - header_size < 4 || !_fs.seekPos(_audio_file, atomStart + header_size + 4)))
        return 0;

      const uint32_t pos = find_m4a_atom(atomStart + atomSize, atomName, end, depth + 1);
      if (pos)
        return pos;
    }
    f_pos = atomStart + atomSize;
    if (!_fs.seekPos(_audio_file, f_pos))
      return 0;
  }
  return 0;
}


void Audio::seek_m4a_ilst()
{  // ilist - item list atom, contains the metadata
  if (!_audio_file || !_fs.seekPos(_audio_file, 0))
    return;

  uint32_t list_end;
  const uint32_t start = find_m4a_atom(_file_size, "ilst", list_end);
  if (!start)
  {
    printProcessLog(AUDIOLOG_M4A_ATOM_NOT_FOUND, "ilst");
  }
  else
  {
    uint32_t cover_end, data_end;
    if (_cover_enabled && m_f_psramFound && find_m4a_atom(list_end, "covr", cover_end) &&
        find_m4a_atom(cover_end, "data", data_end))
    {
      const size_t position = _fs.getPos(_audio_file);
      uint8_t format[4];
      if (position && position < data_end && data_end - position > 8 &&
          _fs.readFromFileExact(_audio_file, format, sizeof(format)))
      {
        const uint32_t type = bigEndian(format, 4);
        if (type == 13 || type == 14)
        {
          _cover_is_png = type == 14;
          _cover_offset = position + 8;
          _cover_length = data_end - _cover_offset;
        }
      }
    }

    const size_t length = min(list_end - start, 1024u);
    if (_fs.readFromFileExact(_audio_file, m_ibuff, length, start))
    {
      readM4aMetadata(reinterpret_cast<const uint8_t*>(m_ibuff), length, false);
      m_f_m4aID3dataAreRead = true;
    }
    m_ibuff[0] = 0;
  }

  if (!_fs.seekPos(_audio_file, 0))
    stopSong();
}


void Audio::seek_m4a_stsz()
{
  struct m4a_Atom
  {
    int pos;
    int size;
    char name[5] = {0};
  } atom, at, tmp;

  auto atomItems = [&](uint32_t startPos) {  // lambda, inner function
    _fs.seekPos(_audio_file, startPos);
    char temp[5] = {0};
    if (_fs.readFromFile(_audio_file, temp, 4) != 4)
    {
      atom.size = 0;
      return atom;
    }
    atom.size = bigEndian((uint8_t*)temp, 4);
    if (_fs.readFromFile(_audio_file, atom.name, 4) != 4)
    {
      atom.size = 0;
      return atom;
    }
    atom.name[4] = '\0';
    atom.pos = startPos;
    return atom;
  };
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  uint32_t stsdPos = 0;
  uint16_t stsdSize = 0;
  bool found = false;
  uint32_t seekpos = 0;
  uint32_t filesize = getFileSize();
  char name[6][5] = {"moov", "trak", "mdia", "minf", "stbl", "stsz"};
  char noe[4] = {0};

  if (!_audio_file)
    return;  // guard

  at.pos = 0;
  at.size = filesize;
  seekpos = 0;

  for (int i = 0; i < 6; i++)
  {
    found = false;
    while (seekpos < at.pos + at.size)
    {
      tmp = atomItems(seekpos);
      if (tmp.size < 8 || seekpos > filesize || static_cast<uint32_t>(tmp.size) > filesize - seekpos)
        goto noSuccess;

      seekpos += tmp.size;
      //  log_i("tmp.name %s, tmp.size %i, seekpos %i", tmp.name, tmp.size, seekpos);
      if (strcmp(tmp.name, name[i]) == 0)
      {
        memcpy((void*)&at, (void*)&tmp, sizeof(tmp));
        found = true;
      }
      log_i("name %s pos %d, size %d", tmp.name, tmp.pos, tmp.size);
      if (strcmp(tmp.name, "stsd") == 0)
      {  // in stsd we can found mp4a atom that contains the audioitems
        stsdPos = tmp.pos;
        stsdSize = tmp.size;
      }
    }
    if (!found)
      goto noSuccess;
    seekpos = at.pos + 8;  // 4 bytes size + 4 bytes name
  }
  seekpos += 8;  // 1 byte version + 3 bytes flags + 4  bytes sample size
  _fs.seekPos(_audio_file, seekpos);
  if (_fs.readFromFile(_audio_file, noe, 4) != 4)
    goto noSuccess;
  m_stsz_numEntries = bigEndian((uint8_t*)noe, 4);
  log_i("number of entries in stsz: %d", m_stsz_numEntries);
  m_stsz_position = seekpos + 4;
  if (stsdSize)
  {
    _fs.seekPos(_audio_file, stsdPos);
    uint8_t data[128];
    const size_t bytes_read = _fs.readFromFile(_audio_file, data, sizeof(data));
    const size_t length = stsdSize < bytes_read ? stsdSize : bytes_read;
    const int offset = specialIndexOf(data, "mp4a", length);
    if (offset > 0 && length - offset >= 30)
    {
      int channel = bigEndian(data + offset + 20, 2);  // audio parameter must be set before starting
      int bps = bigEndian(data + offset + 22, 2);      // the aac decoder. There are RAW blocks only in m4a
      int srate = bigEndian(data + offset + 26, 4);    //
      setBitsPerSample(bps);
      setChannels(channel);
      setSampleRate(srate);
      setBitrate(bps * channel * srate);
      log_i("ch; %i, bps: %i, sr: %i", channel, bps, srate);
    }
  }
  _fs.seekPos(_audio_file, 0);
  return;

noSuccess:
  m_stsz_numEntries = 0;
  m_stsz_position = 0;
  log_e("m4a atom stsz not found");
  _fs.seekPos(_audio_file, 0);
  return;
}


void Audio::readM4aMetadata(const uint8_t* data, size_t length, bool log_values)
{
  for (size_t i = 0; i < sizeof(M4A_METADATA_KEYS) / sizeof(M4A_METADATA_KEYS[0]); ++i)
  {
    const int found = specialIndexOf(data, M4A_METADATA_KEYS[i], length, true);
    if (found <= 0 || static_cast<size_t>(found) + M4A_METADATA_VALUE_OFFSET >= length)
      continue;

    size_t offset = static_cast<size_t>(found) + M4A_METADATA_VALUE_OFFSET;
    if (data[offset] == 0)
      ++offset;

    const size_t available = length - offset;
    const size_t limit = available < M4A_METADATA_MAX_VALUE_LENGTH ? available : M4A_METADATA_MAX_VALUE_LENGTH;
    const size_t value_length = strnlen(reinterpret_cast<const char*>(data + offset), limit);
    snprintf(m_chbuf, m_chbufSize, "%s: %.*s", M4A_METADATA_LABELS[i],
             static_cast<int>(value_length), reinterpret_cast<const char*>(data + offset));
    if (log_values && m_chbuf[0])
      log_i("%s", m_chbuf);
  }
}

