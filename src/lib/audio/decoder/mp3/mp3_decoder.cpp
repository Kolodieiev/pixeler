/*
 * mp3_decoder.cpp
 * libhelix_HMP3DECODER
 *
 *  Created on: 26.10.2018
 *  Updated on: 09.09.2024
 */
#include "mp3_decoder.h"

static const uint8_t m_SYNCWORDH = 0xff;
static const uint8_t m_SYNCWORDL = 0xe0;
static const uint8_t m_SIBYTES_MPEG1_MONO = 17;
static const uint8_t m_SIBYTES_MPEG1_STEREO = 32;
static const uint8_t m_SIBYTES_MPEG2_MONO = 9;
static const uint8_t m_SIBYTES_MPEG2_STEREO = 17;
static const uint8_t m_NGRANS_MPEG1 = 2;
static const uint8_t m_NGRANS_MPEG2 = 1;

/* indexing = [version][layer][bitrate index]
 * bitrate (kbps) of frame
 *   - bitrate index == 0 is "free" mode (bitrate determined on the fly by
 *       counting bits between successive sync words)
 */
static const int16_t bitrateTab[3][3][15] = {
    {
        /* MPEG-1 */
        {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448}, /* Layer 1 */
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},    /* Layer 2 */
        {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320},     /* Layer 3 */
    },
    {
        /* MPEG-2 */
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256}, /* Layer 1 */
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},      /* Layer 2 */
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},      /* Layer 3 */
    },
    {
        /* MPEG-2.5 */
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256}, /* Layer 1 */
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},      /* Layer 2 */
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},      /* Layer 3 */
    },
};

/* indexing = [version][sampleRate][bitRate]
 * for layer3, nSlots = floor(samps/frame * bitRate / sampleRate / 8)
 *   - add one pad slot if necessary
 */
static const int16_t slotTab[3][3][15] = {
    {
        /* MPEG-1 */
        {0, 104, 130, 156, 182, 208, 261, 313, 365, 417, 522, 626, 731, 835, 1044},   /* 44 kHz */
        {0, 96, 120, 144, 168, 192, 240, 288, 336, 384, 480, 576, 672, 768, 960},     /* 48 kHz */
        {0, 144, 180, 216, 252, 288, 360, 432, 504, 576, 720, 864, 1008, 1152, 1440}, /* 32 kHz */
    },
    {
        /* MPEG-2 */
        {0, 26, 52, 78, 104, 130, 156, 182, 208, 261, 313, 365, 417, 470, 522},  /* 22 kHz */
        {0, 24, 48, 72, 96, 120, 144, 168, 192, 240, 288, 336, 384, 432, 480},   /* 24 kHz */
        {0, 36, 72, 108, 144, 180, 216, 252, 288, 360, 432, 504, 576, 648, 720}, /* 16 kHz */
    },
    {
        /* MPEG-2.5 */
        {0, 52, 104, 156, 208, 261, 313, 365, 417, 522, 626, 731, 835, 940, 1044},    /* 11 kHz */
        {0, 48, 96, 144, 192, 240, 288, 336, 384, 480, 576, 672, 768, 864, 960},      /* 12 kHz */
        {0, 72, 144, 216, 288, 360, 432, 504, 576, 720, 864, 1008, 1152, 1296, 1440}, /*  8 kHz */
    },
};

/* indexing = [version][layer]
 * number of samples in one frame (per channel)
 */
static const uint16_t samplesPerFrameTab[3][3] = {
    {384, 1152, 1152}, /* MPEG1 */
    {384, 1152, 576},  /* MPEG2 */
    {384, 1152, 576},  /* MPEG2.5 */
};

/* indexing = [version][mono/stereo]
 * number of bytes in side info section of bitstream
 */
static const uint8_t sideBytesTab[3][2] = {
    {17, 32}, /* MPEG-1:   mono, stereo */
    {9, 17},  /* MPEG-2:   mono, stereo */
    {9, 17},  /* MPEG-2.5: mono, stereo */
};

/* indexing = [version][sampleRate][long (.l) or short (.s) block]
 *   sfBandTable[v][s].l[cb] = index of first bin in critical band cb (long blocks)
 *   sfBandTable[v][s].s[cb] = index of first bin in critical band cb (short blocks)
 */
static const MP3Decoder::SFBandTable_t sfBandTable[3][3] = {
    {/* MPEG-1 (44, 48, 32 kHz) */
     {{0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196, 238, 288, 342, 418, 576},
      {0, 4, 8, 12, 16, 22, 30, 40, 52, 66, 84, 106, 136, 192}},
     {{0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190, 230, 276, 330, 384, 576},
      {0, 4, 8, 12, 16, 22, 28, 38, 50, 64, 80, 100, 126, 192}},
     {{0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194, 240, 296, 364, 448, 550, 576},
      {0, 4, 8, 12, 16, 22, 30, 42, 58, 78, 104, 138, 180, 192}}},
    {
        /* MPEG-2 (22, 24, 16 kHz) */
        {{0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576},
         {0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192}},
        {{0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232, 278, 332, 394, 464, 540, 576},
         {0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 136, 180, 192}},
        {{0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576},
         {0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192}},
    },
    {
        /* MPEG-2.5 (11, 12, 8 kHz) */
        {{0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576},
         {0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192}},
        {{0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576},
         {0, 4, 8, 12, 18, 26, 36, 48, 62, 80, 104, 134, 174, 192}},
        {{0, 12, 24, 36, 48, 60, 72, 88, 108, 132, 160, 192, 232, 280, 336, 400, 476, 566, 568, 570, 572, 574, 576},
         {0, 8, 16, 24, 36, 52, 72, 96, 124, 160, 162, 164, 166, 192}},
    },
};

void MP3Decoder::SetBitstreamPointer(BitStreamInfo_t* bsi, int32_t nBytes, uint8_t* buf)
{
  /* init bitstream */
  bsi->bytePtr = buf;
  bsi->iCache = 0;     /* 4-byte uint32_t */
  bsi->cachedBits = 0; /* i.e. zero bits in cache */
  bsi->nBytes = nBytes;
}

void MP3Decoder::RefillBitstreamCache(BitStreamInfo_t* bsi)
{
  int32_t nBytes = bsi->nBytes;
  if (nBytes >= 4)
  {
    uint8_t* p = bsi->bytePtr;
    bsi->iCache = (static_cast<uint32_t>(p[0]) << 24) |
        (static_cast<uint32_t>(p[1]) << 16) |
        (static_cast<uint32_t>(p[2]) << 8) |
        static_cast<uint32_t>(p[3]);
    bsi->bytePtr = p + 4;
    bsi->cachedBits = 32;
    bsi->nBytes = nBytes - 4;
  }
  else if (nBytes > 0)
  {
    uint32_t cache = 0;
    uint8_t* p = bsi->bytePtr;
    for (int32_t i = 0; i < nBytes; ++i)
    {
      cache = (cache << 8) | static_cast<uint32_t>(p[i]);
    }
    bsi->bytePtr = p + nBytes;
    bsi->iCache = cache << ((4 - nBytes) * 8);
    bsi->cachedBits = 8 * nBytes;
    bsi->nBytes = 0;
  }
  else
  {
    bsi->iCache = 0;
    bsi->cachedBits = 0;
    bsi->nBytes = 0;
  }
}

uint32_t MP3Decoder::GetBits(BitStreamInfo_t* bsi, int32_t nBits)
{
  nBits &= 0x1f;
  if (nBits == 0)
  {
    return 0;
  }
  if (bsi->cachedBits < 0)
  {
    /* bitstream already exhausted; keep tracking over-read for CalcBitsUsed without UB shifts */
    bsi->cachedBits -= nBits;
    return 0;
  }

  uint32_t data = bsi->iCache >> (32 - nBits);
  bsi->iCache <<= nBits;
  bsi->cachedBits -= nBits;

  if (bsi->cachedBits < 0)
  {
    const uint32_t lowBits = static_cast<uint32_t>(-bsi->cachedBits); /* guaranteed 1..31 */
    RefillBitstreamCache(bsi);
    data |= bsi->iCache >> (32 - lowBits);
    bsi->cachedBits -= static_cast<int32_t>(lowBits);
    bsi->iCache <<= lowBits;
  }
  return data;
}

int32_t MP3Decoder::CalcBitsUsed(BitStreamInfo_t* bsi, uint8_t* startBuf, int32_t startOffset)
{
  int32_t bitsUsed;
  bitsUsed = (bsi->bytePtr - startBuf) * 8;
  bitsUsed -= bsi->cachedBits;
  bitsUsed -= startOffset;
  return bitsUsed;
}

int32_t MP3Decoder::CheckPadBit()
{
  return (m_FrameHeader->paddingBit ? 1 : 0);
}

int32_t MP3Decoder::UnpackFrameHeader(uint8_t* buf)
{
  if (!buf || !m_FrameHeader || !m_MP3DecInfo)
  {
    return -1;
  }
  if (buf[0] != m_SYNCWORDH || (buf[1] & m_SYNCWORDL) != m_SYNCWORDL)
  {
    return -1;
  }

  const int32_t verIdx = (buf[1] >> 3) & 0x03;
  const int32_t layer = 4 - ((buf[1] >> 1) & 0x03);
  const int32_t brIdx = (buf[2] >> 4) & 0x0f;
  const int32_t srIdx = (buf[2] >> 2) & 0x03;

  if (verIdx == 1 || srIdx == 3 || layer == 4 || brIdx == 15)
  {
    return -1;
  }

  m_MPEGVersion = static_cast<MPEGVersion_t>(verIdx == 0 ? MPEG25 : ((verIdx & 0x01) ? MPEG1 : MPEG2));
  m_FrameHeader->layer = layer;
  m_FrameHeader->crc = 1 - ((buf[1] >> 0) & 0x01);
  m_FrameHeader->brIdx = brIdx;
  m_FrameHeader->srIdx = srIdx;
  m_FrameHeader->paddingBit = (buf[2] >> 1) & 0x01;
  m_FrameHeader->privateBit = (buf[2] >> 0) & 0x01;
  m_sMode = static_cast<StereoMode_t>((buf[3] >> 6) & 0x03);
  m_FrameHeader->modeExt = (m_sMode == Joint) ? ((buf[3] >> 4) & 0x03) : 0;
  m_FrameHeader->copyFlag = (buf[3] >> 3) & 0x01;
  m_FrameHeader->origFlag = (buf[3] >> 2) & 0x01;
  m_FrameHeader->emphasis = (buf[3] >> 0) & 0x03;

  m_SFBandTable = sfBandTable[m_MPEGVersion][m_FrameHeader->srIdx];

  m_MP3DecInfo->nChans = (m_sMode == Mono ? 1 : 2);
  m_MP3DecInfo->samprate = samplerateTab[m_MPEGVersion][m_FrameHeader->srIdx];
  m_MP3DecInfo->nGrans = (m_MPEGVersion == MPEG1 ? m_NGRANS_MPEG1 : m_NGRANS_MPEG2);
  m_MP3DecInfo->nGranSamps =
      static_cast<int32_t>(samplesPerFrameTab[m_MPEGVersion][m_FrameHeader->layer - 1]) / m_MP3DecInfo->nGrans;
  m_MP3DecInfo->layer = m_FrameHeader->layer;

  if (m_FrameHeader->brIdx)
  {
    m_MP3DecInfo->bitrate =
        static_cast<int32_t>(bitrateTab[m_MPEGVersion][m_FrameHeader->layer - 1][m_FrameHeader->brIdx]) * 1000;
    m_MP3DecInfo->nSlots = static_cast<int32_t>(slotTab[m_MPEGVersion][m_FrameHeader->srIdx][m_FrameHeader->brIdx]) -
        static_cast<int32_t>(sideBytesTab[m_MPEGVersion][(m_sMode == Mono ? 0 : 1)]) - 4 -
        (m_FrameHeader->crc ? 2 : 0) + (m_FrameHeader->paddingBit ? 1 : 0);
  }
  else if (!m_MP3DecInfo->freeBitrateFlag)
  {
    m_MP3DecInfo->bitrate = 0;
    m_MP3DecInfo->nSlots = 0;
  }

  if (m_FrameHeader->crc)
  {
    m_FrameHeader->CRCWord = (static_cast<int32_t>(buf[4]) << 8) | static_cast<int32_t>(buf[5]);
    return 6;
  }

  m_FrameHeader->CRCWord = 0;
  return 4;
}

int32_t MP3Decoder::UnpackSideInfo(uint8_t* buf)
{
  if (!buf || !m_SideInfo || !m_MP3DecInfo)
  {
    return -1;
  }

  int32_t gr, ch, bd, nBytes;
  BitStreamInfo_t bitStreamInfo;
  BitStreamInfo_t* bsi = &bitStreamInfo;
  SideInfoSub_t* sis;

  if (m_MPEGVersion == MPEG1)
  {
    nBytes = (m_sMode == Mono ? m_SIBYTES_MPEG1_MONO : m_SIBYTES_MPEG1_STEREO);
    SetBitstreamPointer(bsi, nBytes, buf);
    m_SideInfo->mainDataBegin = static_cast<int32_t>(GetBits(bsi, 9));
    m_SideInfo->privateBits = static_cast<int32_t>(GetBits(bsi, (m_sMode == Mono ? 5 : 3)));
    for (ch = 0; ch < m_MP3DecInfo->nChans; ch++)
    {
      for (bd = 0; bd < m_MAX_SCFBD; bd++)
      {
        m_SideInfo->scfsi[ch][bd] = static_cast<int32_t>(GetBits(bsi, 1));
      }
    }
  }
  else
  {
    nBytes = (m_sMode == Mono ? m_SIBYTES_MPEG2_MONO : m_SIBYTES_MPEG2_STEREO);
    SetBitstreamPointer(bsi, nBytes, buf);
    m_SideInfo->mainDataBegin = static_cast<int32_t>(GetBits(bsi, 8));
    m_SideInfo->privateBits = static_cast<int32_t>(GetBits(bsi, (m_sMode == Mono ? 1 : 2)));
  }

  for (gr = 0; gr < m_MP3DecInfo->nGrans; gr++)
  {
    for (ch = 0; ch < m_MP3DecInfo->nChans; ch++)
    {
      sis = &m_SideInfoSub[gr][ch];
      sis->part23Length = static_cast<int32_t>(GetBits(bsi, 12));
      sis->nBigvals = static_cast<int32_t>(GetBits(bsi, 9));
      sis->globalGain = static_cast<int32_t>(GetBits(bsi, 8));
      sis->sfCompress = static_cast<int32_t>(GetBits(bsi, (m_MPEGVersion == MPEG1 ? 4 : 9)));
      sis->winSwitchFlag = static_cast<int32_t>(GetBits(bsi, 1));
      if (sis->winSwitchFlag)
      {
        sis->blockType = static_cast<int32_t>(GetBits(bsi, 2));
        sis->mixedBlock = static_cast<int32_t>(GetBits(bsi, 1));
        sis->tableSelect[0] = static_cast<int32_t>(GetBits(bsi, 5));
        sis->tableSelect[1] = static_cast<int32_t>(GetBits(bsi, 5));
        sis->tableSelect[2] = 0;
        sis->subBlockGain[0] = static_cast<int32_t>(GetBits(bsi, 3));
        sis->subBlockGain[1] = static_cast<int32_t>(GetBits(bsi, 3));
        sis->subBlockGain[2] = static_cast<int32_t>(GetBits(bsi, 3));

        if (sis->blockType == 0)
        {
          return -1;
        }
        else if (sis->blockType == 2 && sis->mixedBlock == 0)
        {
          sis->region0Count = 8;
        }
        else
        {
          sis->region0Count = 7;
        }
        sis->region1Count = 20 - sis->region0Count;
      }
      else
      {
        sis->blockType = 0;
        sis->mixedBlock = 0;
        sis->tableSelect[0] = static_cast<int32_t>(GetBits(bsi, 5));
        sis->tableSelect[1] = static_cast<int32_t>(GetBits(bsi, 5));
        sis->tableSelect[2] = static_cast<int32_t>(GetBits(bsi, 5));
        sis->subBlockGain[0] = 0;
        sis->subBlockGain[1] = 0;
        sis->subBlockGain[2] = 0;
        sis->region0Count = static_cast<int32_t>(GetBits(bsi, 4));
        sis->region1Count = static_cast<int32_t>(GetBits(bsi, 3));
      }
      sis->preFlag = (m_MPEGVersion == MPEG1 ? static_cast<int32_t>(GetBits(bsi, 1)) : 0);
      sis->sfactScale = static_cast<int32_t>(GetBits(bsi, 1));
      sis->count1TableSelect = static_cast<int32_t>(GetBits(bsi, 1));
    }
  }

  m_MP3DecInfo->mainDataBegin = m_SideInfo->mainDataBegin;
  if (nBytes != (CalcBitsUsed(bsi, buf, 0) >> 3))
  {
    return -1;
  }
  return nBytes;
}

int32_t MP3Decoder::findSyncWord(uint8_t* buf, int32_t nBytes)
{
  const int32_t mp3FHsize = 4;
  if (!buf || nBytes < mp3FHsize)
  {
    return -1;
  }

  const int32_t limit = nBytes - mp3FHsize;
  int32_t pos = 0;

  while (pos <= limit)
  {
    const uint8_t* found =
        static_cast<const uint8_t*>(memchr(buf + pos, m_SYNCWORDH, static_cast<size_t>(limit - pos + 1)));
    if (!found)
    {
      return -1;
    }

    pos = static_cast<int32_t>(found - buf);

    if ((buf[pos + 1] & m_SYNCWORDL) == m_SYNCWORDL &&
        (buf[pos + 1] & 0x18) != 0x08 &&  // reserved MPEG version
        (buf[pos + 1] & 0x06) == 0x02 &&  // Layer III only
        (buf[pos + 2] & 0xF0) != 0xF0 &&  // wrong bitrate index
        (buf[pos + 2] & 0x0C) != 0x0C)    // wrong sampling rate index
    {
      return pos;
    }

    ++pos;
  }

  return -1;
}

int32_t MP3Decoder::MP3FindFreeSync(uint8_t* buf, uint8_t firstFH[4], int32_t nBytes)
{
  if (!buf || !firstFH || nBytes < 4)
  {
    return -1;
  }

  uint8_t* bufPtr = buf;
  while (nBytes >= 4)
  {
    const int32_t offset = findSyncWord(bufPtr, nBytes);
    if (offset < 0)
    {
      return -1;
    }
    bufPtr += offset;
    nBytes -= offset;
    if ((bufPtr[0] == firstFH[0]) && (bufPtr[1] == firstFH[1]) && ((bufPtr[2] & 0xfc) == (firstFH[2] & 0xfc)))
    {
      int32_t slots = static_cast<int32_t>(bufPtr - buf);
      if ((firstFH[2] >> 1) & 0x01)
      {
        slots--;
      }
      return slots;
    }
    bufPtr += 1;
    nBytes -= 1;
  }
  return -1;
}

void MP3Decoder::MP3GetLastFrameInfo()
{
  if (!m_MP3DecInfo || !m_MP3FrameInfo)
    return;

  if (m_MP3DecInfo->layer != 3)
  {
    m_MP3FrameInfo->bitrate = 0;
    m_MP3FrameInfo->nChans = 0;
    m_MP3FrameInfo->samprate = 0;
    m_MP3FrameInfo->bitsPerSample = 0;
    m_MP3FrameInfo->outputSamps = 0;
    m_MP3FrameInfo->layer = 0;
    m_MP3FrameInfo->version = 0;
  }
  else
  {
    m_MP3FrameInfo->bitrate = m_MP3DecInfo->bitrate;
    m_MP3FrameInfo->nChans = m_MP3DecInfo->nChans;
    m_MP3FrameInfo->samprate = m_MP3DecInfo->samprate;
    m_MP3FrameInfo->bitsPerSample = 16;
    m_MP3FrameInfo->outputSamps = m_MP3DecInfo->nChans * static_cast<int32_t>(samplesPerFrameTab[m_MPEGVersion][m_MP3DecInfo->layer - 1]);
    m_MP3FrameInfo->layer = m_MP3DecInfo->layer;
    m_MP3FrameInfo->version = m_MPEGVersion;
  }
}

int32_t MP3Decoder::getSampRate()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->samprate : 0;
}

int32_t MP3Decoder::getChannels()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->nChans : 0;
}

int32_t MP3Decoder::getBitsPerSample()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->bitsPerSample : 0;
}

int32_t MP3Decoder::getBitrate()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->bitrate : 0;
}

int32_t MP3Decoder::getOutputSamps()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->outputSamps : 0;
}

int32_t MP3Decoder::getLayer()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->layer : 0;
}

int32_t MP3Decoder::getVersion()
{
  return m_MP3FrameInfo ? m_MP3FrameInfo->version : 0;
}

int32_t MP3Decoder::MP3GetNextFrameInfo(uint8_t* buf)
{
  if (!isInit() || !buf)
  {
    return ERR_MP3_NULL_POINTER;
  }
  if (UnpackFrameHeader(buf) == -1 || m_MP3DecInfo->layer != 3)
  {
    return ERR_MP3_INVALID_FRAMEHEADER;
  }
  MP3GetLastFrameInfo();
  return ERR_MP3_NONE;
}

void MP3Decoder::MP3ClearBadFrame(int16_t* outbuf)
{
  if (!outbuf || !m_MP3DecInfo)
  {
    return;
  }
  const int32_t nSamps = m_MP3DecInfo->nGrans * m_MP3DecInfo->nGranSamps * m_MP3DecInfo->nChans;
  if (nSamps > 0)
  {
    memset(outbuf, 0, static_cast<size_t>(nSamps) * sizeof(int16_t));
  }
}

int32_t MP3Decoder::decode(uint8_t* inbuf, int32_t* bytesLeft, int16_t* outbuf, int32_t useSize)
{
  int32_t offset, bitOffset, mainBits, gr, ch, fhBytes, siBytes, freeFrameBytes;
  int32_t prevBitOffset, sfBlockBits, huffBlockBits;
  uint8_t* mainPtr;

  if (!isInit() || !inbuf || !bytesLeft || !outbuf)
  {
    return ERR_MP3_NULL_POINTER;
  }
  if (*bytesLeft < 4)
  {
    return ERR_MP3_INDATA_UNDERFLOW;
  }
  /* if CRC bit is 0, 2-byte CRC follows the 4-byte frame header */
  if (((inbuf[1] & 0x01) == 0) && (*bytesLeft < 6))
  {
    return ERR_MP3_INDATA_UNDERFLOW;
  }

  /* unpack frame header */
  fhBytes = UnpackFrameHeader(inbuf);
  if (fhBytes < 0 || m_MP3DecInfo->layer != 3)
  {
    return ERR_MP3_INVALID_FRAMEHEADER;
  }

  const int32_t expectedSiBytes = (m_MPEGVersion == MPEG1) ? (m_sMode == Mono ? m_SIBYTES_MPEG1_MONO : m_SIBYTES_MPEG1_STEREO) : (m_sMode == Mono ? m_SIBYTES_MPEG2_MONO : m_SIBYTES_MPEG2_STEREO);
  if (*bytesLeft < fhBytes + expectedSiBytes)
  {
    MP3ClearBadFrame(outbuf);
    return ERR_MP3_INDATA_UNDERFLOW;
  }

  inbuf += fhBytes;

  /* unpack side info */
  siBytes = UnpackSideInfo(inbuf);
  if (siBytes < 0)
  {
    MP3ClearBadFrame(outbuf);
    return ERR_MP3_INVALID_SIDEINFO;
  }
  inbuf += siBytes;
  const int32_t headerBytes = fhBytes + siBytes;
  const int32_t dataBytesLeft = *bytesLeft - headerBytes;

  /* if free mode, calculate bitrate and nSlots manually */
  if (m_MP3DecInfo->bitrate == 0 || m_MP3DecInfo->freeBitrateFlag)
  {
    if (!m_MP3DecInfo->freeBitrateFlag)
    {
      m_MP3DecInfo->freeBitrateFlag = 1;
      m_MP3DecInfo->freeBitrateSlots = MP3FindFreeSync(inbuf, inbuf - headerBytes, dataBytesLeft);
      if (m_MP3DecInfo->freeBitrateSlots < 0)
      {
        MP3ClearBadFrame(outbuf);
        m_MP3DecInfo->freeBitrateFlag = 0;
        return ERR_MP3_FREE_BITRATE_SYNC;
      }
      freeFrameBytes = m_MP3DecInfo->freeBitrateSlots + headerBytes;
      const int32_t frameSamps = m_MP3DecInfo->nGrans * m_MP3DecInfo->nGranSamps;
      if (frameSamps <= 0)
      {
        MP3ClearBadFrame(outbuf);
        m_MP3DecInfo->freeBitrateFlag = 0;
        return ERR_MP3_INVALID_FRAMEHEADER;
      }
      m_MP3DecInfo->bitrate = static_cast<int32_t>(
          (static_cast<int64_t>(freeFrameBytes) * m_MP3DecInfo->samprate * 8) / frameSamps);
    }
    m_MP3DecInfo->nSlots = m_MP3DecInfo->freeBitrateSlots + CheckPadBit();
  }

  if (useSize)
  {
    m_MP3DecInfo->nSlots = dataBytesLeft;
    if (m_MP3DecInfo->mainDataBegin != 0 || m_MP3DecInfo->nSlots <= 0 || m_MP3DecInfo->nSlots > (INT32_MAX / 8))
    {
      MP3ClearBadFrame(outbuf);
      return ERR_MP3_INVALID_FRAMEHEADER;
    }
    m_MP3DecInfo->mainDataBytes = m_MP3DecInfo->nSlots;
    mainPtr = inbuf;
    inbuf += m_MP3DecInfo->nSlots;
    *bytesLeft -= headerBytes + m_MP3DecInfo->nSlots;
  }
  else
  {
    if (m_MP3DecInfo->nSlots < 0 || m_MP3DecInfo->nSlots > m_MAINBUF_SIZE)
    {
      MP3ClearBadFrame(outbuf);
      return ERR_MP3_INVALID_FRAMEHEADER;
    }
    if (m_MP3DecInfo->nSlots > dataBytesLeft)
    {
      MP3ClearBadFrame(outbuf);
      return ERR_MP3_INDATA_UNDERFLOW;
    }
    if (m_MP3DecInfo->mainDataBytes >= m_MP3DecInfo->mainDataBegin)
    {
      if (m_MP3DecInfo->mainDataBegin < 0 || m_MP3DecInfo->mainDataBegin + m_MP3DecInfo->nSlots > m_MAINBUF_SIZE)
      {
        MP3ClearBadFrame(outbuf);
        return ERR_MP3_INVALID_FRAMEHEADER;
      }
      underflowCounter = 0;
      if (m_MP3DecInfo->mainDataBegin > 0)
      {
        memmove(m_MP3DecInfo->mainBuf,
                m_MP3DecInfo->mainBuf + m_MP3DecInfo->mainDataBytes - m_MP3DecInfo->mainDataBegin,
                static_cast<size_t>(m_MP3DecInfo->mainDataBegin));
      }
      memcpy(m_MP3DecInfo->mainBuf + m_MP3DecInfo->mainDataBegin, inbuf, static_cast<size_t>(m_MP3DecInfo->nSlots));
      m_MP3DecInfo->mainDataBytes = m_MP3DecInfo->mainDataBegin + m_MP3DecInfo->nSlots;
      inbuf += m_MP3DecInfo->nSlots;
      *bytesLeft -= headerBytes + m_MP3DecInfo->nSlots;
      mainPtr = m_MP3DecInfo->mainBuf;
    }
    else
    {
      /* not enough data in bit reservoir from previous frames */
      if (underflowCounter < 4)
      {
        underflowCounter++;
      }
      if (m_MP3DecInfo->mainDataBytes + m_MP3DecInfo->nSlots > m_MAINBUF_SIZE)
      {
        const int32_t keep = m_MAINBUF_SIZE - m_MP3DecInfo->nSlots;
        if (keep > 0)
        {
          memmove(m_MP3DecInfo->mainBuf,
                  m_MP3DecInfo->mainBuf + (m_MP3DecInfo->mainDataBytes - keep),
                  static_cast<size_t>(keep));
        }
        m_MP3DecInfo->mainDataBytes = keep;
      }
      memcpy(m_MP3DecInfo->mainBuf + m_MP3DecInfo->mainDataBytes, inbuf, static_cast<size_t>(m_MP3DecInfo->nSlots));
      m_MP3DecInfo->mainDataBytes += m_MP3DecInfo->nSlots;
      inbuf += m_MP3DecInfo->nSlots;
      *bytesLeft -= headerBytes + m_MP3DecInfo->nSlots;
      MP3ClearBadFrame(outbuf);
      if (underflowCounter < 4)
      {
        MP3GetLastFrameInfo();
        return ERR_MP3_NONE;
      }
      return ERR_MP3_MAINDATA_UNDERFLOW;
    }
  }

  bitOffset = 0;
  mainBits = m_MP3DecInfo->mainDataBytes * 8;

  for (gr = 0; gr < m_MP3DecInfo->nGrans; gr++)
  {
    for (ch = 0; ch < m_MP3DecInfo->nChans; ch++)
    {
      prevBitOffset = bitOffset;
      offset = UnpackScaleFactors(mainPtr, &bitOffset, mainBits, gr, ch);
      if (offset < 0)
      {
        MP3ClearBadFrame(outbuf);
        return ERR_MP3_INVALID_SCALEFACT;
      }

      sfBlockBits = 8 * offset - prevBitOffset + bitOffset;
      huffBlockBits = m_MP3DecInfo->part23Length[gr][ch] - sfBlockBits;
      mainPtr += offset;
      mainBits -= sfBlockBits;

      if (huffBlockBits < 0 || mainBits < huffBlockBits)
      {
        MP3ClearBadFrame(outbuf);
        return ERR_MP3_INVALID_SCALEFACT;
      }

      prevBitOffset = bitOffset;
      offset = DecodeHuffman(mainPtr, &bitOffset, huffBlockBits, gr, ch);
      if (offset < 0)
      {
        MP3ClearBadFrame(outbuf);
        return ERR_MP3_INVALID_HUFFCODES;
      }
      mainPtr += offset;
      mainBits -= (8 * offset - prevBitOffset + bitOffset);
    }

    if (MP3Dequantize(gr) < 0)
    {
      MP3ClearBadFrame(outbuf);
      return ERR_MP3_INVALID_DEQUANTIZE;
    }

    for (ch = 0; ch < m_MP3DecInfo->nChans; ch++)
    {
      if (IMDCT(gr, ch) < 0)
      {
        MP3ClearBadFrame(outbuf);
        return ERR_MP3_INVALID_IMDCT;
      }
    }

    if (Subband(outbuf + gr * m_MP3DecInfo->nGranSamps * m_MP3DecInfo->nChans) < 0)
    {
      MP3ClearBadFrame(outbuf);
      return ERR_MP3_INVALID_SUBBAND;
    }
  }

  MP3GetLastFrameInfo();
  return ERR_MP3_NONE;
}

void MP3Decoder::clearBuffer(void)
{
  if (m_MP3DecInfo)
    memset(m_MP3DecInfo, 0, sizeof(MP3DecInfo_t));
  if (m_SideInfo)
    memset(m_SideInfo, 0, sizeof(SideInfo_t));
  if (m_FrameHeader)
    memset(m_FrameHeader, 0, sizeof(FrameHeader_t));
  if (m_HuffmanInfo)
    memset(m_HuffmanInfo, 0, sizeof(HuffmanInfo_t));
  if (m_DequantInfo)
    memset(m_DequantInfo, 0, sizeof(DequantInfo_t));
  if (m_IMDCTInfo)
    memset(m_IMDCTInfo, 0, sizeof(IMDCTInfo_t));
  if (m_SubbandInfo)
    memset(m_SubbandInfo, 0, sizeof(SubbandInfo_t));
  if (m_ScaleFactorJS)
    memset(m_ScaleFactorJS, 0, sizeof(ScaleFactorJS_t));
  if (m_MP3FrameInfo)
    memset(m_MP3FrameInfo, 0, sizeof(MP3FrameInfo_t));

  memset(m_ScaleFactorInfoSub, 0, sizeof(m_ScaleFactorInfoSub));
  memset(m_CriticalBandInfo, 0, sizeof(m_CriticalBandInfo));
  memset(m_SideInfoSub, 0, sizeof(m_SideInfoSub));
  memset(&m_SFBandTable, 0, sizeof(m_SFBandTable));
  m_sMode = Stereo;
  m_MPEGVersion = MPEG1;
  underflowCounter = 0;
}

#ifdef CONFIG_IDF_TARGET_ESP32S3
// ESP32-S3: If there is PSRAM, prefer it
#define __malloc_heap_psram(size) \
  heap_caps_malloc_prefer(size, 2, MALLOC_CAP_DEFAULT | MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL)
#else
// ESP32, PSRAM is too slow, prefer SRAM
#define __malloc_heap_psram(size) \
  heap_caps_malloc_prefer(size, 2, MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL, MALLOC_CAP_DEFAULT | MALLOC_CAP_SPIRAM)
#endif

bool MP3Decoder::allocateBuffers(void)
{
  if (!m_MP3DecInfo)
  {
    m_MP3DecInfo = (MP3DecInfo_t*)__malloc_heap_psram(sizeof(MP3DecInfo_t));
  }
  if (!m_FrameHeader)
  {
    m_FrameHeader = (FrameHeader_t*)__malloc_heap_psram(sizeof(FrameHeader_t));
  }
  if (!m_SideInfo)
  {
    m_SideInfo = (SideInfo_t*)__malloc_heap_psram(sizeof(SideInfo_t));
  }
  if (!m_ScaleFactorJS)
  {
    m_ScaleFactorJS = (ScaleFactorJS_t*)__malloc_heap_psram(sizeof(ScaleFactorJS_t));
  }
  if (!m_HuffmanInfo)
  {
    m_HuffmanInfo = (HuffmanInfo_t*)__malloc_heap_psram(sizeof(HuffmanInfo_t));
  }
  if (!m_DequantInfo)
  {
    m_DequantInfo = (DequantInfo_t*)__malloc_heap_psram(sizeof(DequantInfo_t));
  }
  if (!m_IMDCTInfo)
  {
    m_IMDCTInfo = (IMDCTInfo_t*)__malloc_heap_psram(sizeof(IMDCTInfo_t));
  }
  if (!m_SubbandInfo)
  {
    m_SubbandInfo = (SubbandInfo_t*)__malloc_heap_psram(sizeof(SubbandInfo_t));
  }
  if (!m_MP3FrameInfo)
  {
    m_MP3FrameInfo = (MP3FrameInfo_t*)__malloc_heap_psram(sizeof(MP3FrameInfo_t));
  }

  if (!m_MP3DecInfo || !m_FrameHeader || !m_SideInfo || !m_ScaleFactorJS || !m_HuffmanInfo ||
      !m_DequantInfo || !m_IMDCTInfo || !m_SubbandInfo || !m_MP3FrameInfo)
  {
    freeBuffers();
    log_e("not enough memory to allocate mp3decoder buffers");
    return false;
  }
  clearBuffer();
  return true;
}

bool MP3Decoder::isInit(void)
{
  if (!m_MP3DecInfo || !m_FrameHeader || !m_SideInfo || !m_ScaleFactorJS || !m_HuffmanInfo ||
      !m_DequantInfo || !m_IMDCTInfo || !m_SubbandInfo || !m_MP3FrameInfo)
  {
    return false;
  }
  return true;
}

void MP3Decoder::freeBuffers()
{
  //    uint32_t i = ESP.getFreeHeap();

  if (m_MP3DecInfo)
  {
    free(m_MP3DecInfo);
    m_MP3DecInfo = NULL;
  }
  if (m_FrameHeader)
  {
    free(m_FrameHeader);
    m_FrameHeader = NULL;
  }
  if (m_SideInfo)
  {
    free(m_SideInfo);
    m_SideInfo = NULL;
  }
  if (m_ScaleFactorJS)
  {
    free(m_ScaleFactorJS);
    m_ScaleFactorJS = NULL;
  }
  if (m_HuffmanInfo)
  {
    free(m_HuffmanInfo);
    m_HuffmanInfo = NULL;
  }
  if (m_DequantInfo)
  {
    free(m_DequantInfo);
    m_DequantInfo = NULL;
  }
  if (m_IMDCTInfo)
  {
    free(m_IMDCTInfo);
    m_IMDCTInfo = NULL;
  }
  if (m_SubbandInfo)
  {
    free(m_SubbandInfo);
    m_SubbandInfo = NULL;
  }
  if (m_MP3FrameInfo)
  {
    free(m_MP3FrameInfo);
    m_MP3FrameInfo = NULL;
  }

  //    log_i("MP3Decoder: %lu bytes memory was freed", ESP.getFreeHeap() - i);
}
