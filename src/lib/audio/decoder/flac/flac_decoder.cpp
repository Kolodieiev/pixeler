/*
 * flac_decoder.cpp
 * Java source code from https://www.nayuki.io/page/simple-flac-implementation
 * adapted to ESP32
 *
 * Created on: Jul 03,2020
 * Updated on: Mar 29,2025
 *
 * Author: Wolle
 *
 */
#include "flac_decoder.h"

#include <vector>
using namespace std;

#define FLAC_MAX_OUTBUFFSIZE 4096 * 2

//----------------------------------------------------------------------------------------------------------------------
//          FLAC INI SECTION
//----------------------------------------------------------------------------------------------------------------------

// prefer PSRAM
#define __malloc_heap_psram(size) \
  heap_caps_malloc_prefer(size, 2, MALLOC_CAP_DEFAULT | MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL)

bool FlacDecoder::allocateBuffers(void)
{
  if (!FLACFrameHeader)
  {
    FLACFrameHeader = (FLACFrameHeader_t*)__malloc_heap_psram(sizeof(FLACFrameHeader_t));
  }
  if (!FLACMetadataBlock)
  {
    FLACMetadataBlock = (FLACMetadataBlock_t*)__malloc_heap_psram(sizeof(FLACMetadataBlock_t));
  }
  if (!s_flacStreamTitle)
  {
    s_flacStreamTitle = (char*)__malloc_heap_psram(256);
  }

  if (!FLACFrameHeader || !FLACMetadataBlock || !s_flacStreamTitle)
  {
    log_e("not enough memory to allocate flacdecoder buffers");
    freeBuffers();
    return false;
  }

  if (psramInit())
    s_samplesBuffer = (int32_t**)ps_calloc(FLAC_MAX_CHANNELS, sizeof(int32_t*));
  if (!s_samplesBuffer)
    s_samplesBuffer = (int32_t**)calloc(FLAC_MAX_CHANNELS, sizeof(int32_t*));
  if (!s_samplesBuffer)
  {
    log_e("not enough memory to allocate flacdecoder buffers");
    freeBuffers();
    return false;
  }
  for (int32_t i = 0; i < FLAC_MAX_CHANNELS; i++)
  {
    if (psramInit())
      s_samplesBuffer[i] = (int32_t*)ps_malloc((size_t)s_maxBlocksize * sizeof(int32_t));
    if (!s_samplesBuffer[i])
      s_samplesBuffer[i] = (int32_t*)malloc((size_t)s_maxBlocksize * sizeof(int32_t));
    if (!s_samplesBuffer[i])
    {
      log_e("not enough memory to allocate flacdecoder buffers");
      freeBuffers();
      return false;
    }
  }

  clearBuffer();
  setDefaults();
  s_flacPageNr = 0;
  return true;
}
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::clearBuffer()
{
  if (FLACFrameHeader)
    memset(FLACFrameHeader, 0, sizeof(FLACFrameHeader_t));
  if (FLACMetadataBlock)
    memset(FLACMetadataBlock, 0, sizeof(FLACMetadataBlock_t));

  if (s_samplesBuffer)
  {
    for (int32_t i = 0; i < FLAC_MAX_CHANNELS; i++)
    {
      if (s_samplesBuffer[i])
        memset(s_samplesBuffer[i], 0, s_maxBlocksize * sizeof(int32_t));
    }
  }

  s_flacSegmTableVec.clear();
  s_flacSegmTableVec.shrink_to_fit();
  s_flacStatus = DECODE_FRAME;
}
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::freeBuffers()
{
  if (FLACFrameHeader)
  {
    free(FLACFrameHeader);
    FLACFrameHeader = NULL;
  }
  if (FLACMetadataBlock)
  {
    free(FLACMetadataBlock);
    FLACMetadataBlock = NULL;
  }
  if (s_flacStreamTitle)
  {
    free(s_flacStreamTitle);
    s_flacStreamTitle = NULL;
  }
  if (s_flacVendorString)
  {
    free(s_flacVendorString);
    s_flacVendorString = NULL;
  }

  if (s_samplesBuffer)
  {
    for (int32_t i = 0; i < FLAC_MAX_CHANNELS; i++)
    {
      if (s_samplesBuffer[i])
      {
        free(s_samplesBuffer[i]);
      }
    }
    free(s_samplesBuffer);
    s_samplesBuffer = NULL;
  }
  _lpc_order = 0;
  s_flacSegmTableVec.clear();
  s_flacSegmTableVec.shrink_to_fit();
  s_flacBlockPicItem.clear();
  s_flacBlockPicItem.shrink_to_fit();
}
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::setDefaults()
{
  _lpc_order = 0;
  s_flacSegmTableVec.clear();
  s_flacSegmTableVec.shrink_to_fit();
  s_flacBlockPicItem.clear();
  s_flacBlockPicItem.shrink_to_fit();
  s_flac_bitBuffer = 0;
  s_flacBitrate = 0;
  s_flacBlockPicLenUntilFrameEnd = 0;
  s_flacCurrentFilePos = 0;
  s_flacBlockPicPos = 0;
  s_flacBlockPicLen = 0;
  s_flacRemainBlockPicLen = 0;
  s_flacAudioDataStart = 0;
  s_numOfOutSamples = 0;
  s_offset = 0;
  s_flacValidSamples = 0;
  s_rIndex = 0;
  s_flacStatus = DECODE_FRAME;
  s_flacCompressionRatio = 0;
  s_flacBitBufferLen = 0;
  s_flac_pageSegments = 0;
  s_f_flacNewStreamtitle = false;
  s_f_flacFirstCall = true;
  s_f_oggWrapper = false;
  s_f_lastMetaDataBlock = false;
  s_f_flacNewMetadataBlockPicture = false;
  s_f_flacParseOgg = false;
  s_f_bitReaderError = false;
  s_nBytes = 0;
}
//----------------------------------------------------------------------------------------------------------------------
//            B I T R E A D E R
//----------------------------------------------------------------------------------------------------------------------
static const uint32_t mask[] = {0x00000000, 0x00000001, 0x00000003, 0x00000007, 0x0000000f, 0x0000001f, 0x0000003f,
                                0x0000007f, 0x000000ff, 0x000001ff, 0x000003ff, 0x000007ff, 0x00000fff, 0x00001fff,
                                0x00003fff, 0x00007fff, 0x0000ffff, 0x0001ffff, 0x0003ffff, 0x0007ffff, 0x000fffff,
                                0x001fffff, 0x003fffff, 0x007fffff, 0x00ffffff, 0x01ffffff, 0x03ffffff, 0x07ffffff,
                                0x0fffffff, 0x1fffffff, 0x3fffffff, 0x7fffffff, 0xffffffff};

uint32_t FlacDecoder::readUint(uint8_t nBits, int32_t* bytesLeft)
{
  if (s_f_bitReaderError || nBits == 0)
    return 0;

  while (s_flacBitBufferLen < nBits)
  {
    if (*bytesLeft <= 0)
    {
      log_e("error in bitreader");
      s_f_bitReaderError = true;
      return 0;
    }
    const uint8_t temp = s_flacInptr[s_rIndex++];
    (*bytesLeft)--;
    s_flac_bitBuffer = (s_flac_bitBuffer << 8) | temp;
    s_flacBitBufferLen += 8;
  }
  s_flacBitBufferLen -= nBits;
  uint32_t result = static_cast<uint32_t>(s_flac_bitBuffer >> s_flacBitBufferLen);
  if (nBits < 32)
    result &= mask[nBits];
  return result;
}

int32_t FlacDecoder::readSignedInt(int32_t nBits, int32_t* bytesLeft)
{
  if (nBits <= 0)
    return 0;

  const uint32_t raw = readUint(static_cast<uint8_t>(nBits), bytesLeft);
  if (nBits >= 32)
    return static_cast<int32_t>(raw);

  const uint32_t shift = static_cast<uint32_t>(32 - nBits);
  return static_cast<int32_t>(raw << shift) >> shift;
}

int32_t FlacDecoder::readRiceSignedInt(uint8_t param, int32_t* bytesLeft)
{
  uint32_t val = 0;
  while (readUint(1, bytesLeft) == 0)
  {
    if (s_f_bitReaderError)
      return 0;
    val++;
  }
  val = (val << param) | readUint(param, bytesLeft);
  return static_cast<int32_t>((val >> 1) ^ -(val & 1u));
}

void FlacDecoder::alignToByte()
{
  s_flacBitBufferLen &= ~7u;
}
//----------------------------------------------------------------------------------------------------------------------
//              F L A C - D E C O D E R
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::setRawBlockParams(uint8_t Chans, uint32_t SampRate, uint8_t BPS, uint32_t tsis, uint32_t AuDaLength)
{
  FLACMetadataBlock->numChannels = Chans;
  FLACMetadataBlock->sampleRate = SampRate;
  FLACMetadataBlock->bitsPerSample = BPS;
  FLACMetadataBlock->totalSamples = tsis;  // total samples in stream
  FLACMetadataBlock->audioDataLength = AuDaLength;
}
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::reset()
{  // set var to default
  setDefaults();
  clearBuffer();
}
//----------------------------------------------------------------------------------------------------------------------
int32_t FlacDecoder::findSyncWord(unsigned char* buf, int32_t nBytes)
{
  int32_t i = specialIndexOf(buf, "OggS", nBytes);
  if (i == 0)
  {
    s_f_bitReaderError = false;
    return 0;
  }  // flag has ogg wrapper

  if (s_f_oggWrapper && i > 0)
  {
    s_f_bitReaderError = false;
    return i;
  }
  else
  {
    /* find byte-aligned sync code - need 14 matching bits */
    for (i = 0; i < nBytes - 1; i++)
    {
      if ((buf[i + 0] & 0xFF) == 0xFF && (buf[i + 1] & 0xFC) == 0xF8)
      {  // <14> Sync code '11111111111110xx'
        if (i)
          reset();
        //    s_f_bitReaderError = false;
        return i;
      }
    }
  }
  return -1;
}
//----------------------------------------------------------------------------------------------------------------------
bool FlacDecoder::findMagicWord(unsigned char* buf, int32_t nBytes)
{
  int32_t idx = specialIndexOf(buf, "fLaC", nBytes);
  if (idx > 0)
  {  // Metadatablock follows
    idx += 4;
    bool lmdbf = ((buf[idx + 1] & 0x80) == 0x80);                               // Last-metadata-block flag
    uint8_t bt = (buf[idx + 1] & 0x7F);                                         // block type
    uint32_t lomd = (buf[idx + 2] << 16) + (buf[idx + 3] << 8) + buf[idx + 4];  // Length of metadata to follow

    (void)lmdbf;
    (void)bt;
    (void)lomd;
    // log_i("Last-metadata-block flag: %d", lmdbf);
    // log_i("block type: %d", bt);
    // log_i("Length (in bytes) of metadata to follow: %d", lomd);
    return true;
  }
  return false;
}
//----------------------------------------------------------------------------------------------------------------------
char* FlacDecoder::getStreamTitle()
{
  if (s_f_flacNewStreamtitle)
  {
    s_f_flacNewStreamtitle = false;
    return s_flacStreamTitle;
  }
  return NULL;
}
//----------------------------------------------------------------------------------------------------------------------
int32_t FlacDecoder::parseOGG(uint8_t* inbuf, int32_t* bytesLeft)
{  // reference https://www.xiph.org/ogg/doc/rfc3533.txt

  s_f_flacParseOgg = false;
  int32_t idx = specialIndexOf(inbuf, "OggS", 6);
  if (idx != 0)
    return ERR_FLAC_DECODER_ASYNC;

  uint8_t version = *(inbuf + 4);
  (void)version;
  uint8_t headerType = *(inbuf + 5);
  (void)headerType;
  uint64_t granulePosition = (uint64_t)*(inbuf + 13) << 56;  // granule_position: an 8 Byte field containing -
  granulePosition += (uint64_t)*(inbuf + 12) << 48;          // position information. For an audio stream, it MAY
  granulePosition += (uint64_t)*(inbuf + 11) << 40;          // contain the total number of PCM samples encoded
  granulePosition += (uint64_t)*(inbuf + 10) << 32;          // after including all frames finished on this page.
  granulePosition += *(inbuf + 9) << 24;                     // This is a hint for the decoder and gives it some timing
  granulePosition += *(inbuf + 8) << 16;                     // and position information. A special value of -1 (in two's
  granulePosition += *(inbuf + 7) << 8;                      // complement) indicates that no packets finish on this page.
  granulePosition += *(inbuf + 6);
  (void)granulePosition;
  uint32_t bitstreamSerialNr = *(inbuf + 17) << 24;  // bitstream_serial_number: a 4 Byte field containing the
  bitstreamSerialNr += *(inbuf + 16) << 16;          // unique serial number by which the logical bitstream
  bitstreamSerialNr += *(inbuf + 15) << 8;           // is identified.
  bitstreamSerialNr += *(inbuf + 14);
  (void)bitstreamSerialNr;
  uint32_t pageSequenceNr = *(inbuf + 21) << 24;  // page_sequence_number: a 4 Byte field containing the sequence
  pageSequenceNr += *(inbuf + 20) << 16;          // number of the page so the decoder can identify page loss
  pageSequenceNr += *(inbuf + 19) << 8;           // This sequence number is increasing on each logical bitstream
  pageSequenceNr += *(inbuf + 18);
  (void)pageSequenceNr;
  uint32_t CRCchecksum = *(inbuf + 25) << 24;
  CRCchecksum += *(inbuf + 24) << 16;
  CRCchecksum += *(inbuf + 23) << 8;
  CRCchecksum += *(inbuf + 22);
  (void)CRCchecksum;
  uint8_t pageSegments = *(inbuf + 26);  // giving the number of segment entries

  // read the segment table (contains pageSegments bytes),  1...251: Length of the frame in bytes,
  // 255: A second byte is needed.  The total length is first_byte + second byte
  s_flacSegmTableVec.clear();
  s_flacSegmTableVec.shrink_to_fit();
  for (int32_t i = 0; i < pageSegments; i++)
  {
    int32_t n = *(inbuf + 27 + i);
    while (*(inbuf + 27 + i) == 255)
    {
      i++;
      if (i == pageSegments)
        break;
      n += *(inbuf + 27 + i);
    }
    s_flacSegmTableVec.insert(s_flacSegmTableVec.begin(), n);
  }
  // for(int32_t i = 0; i< s_flacSegmTableVec.size(); i++){log_w("%i", s_flacSegmTableVec[i]);}

  bool continuedPage = headerType & 0x01;  // set: page contains data of a packet continued from the previous page
  bool firstPage = headerType & 0x02;      // set: this is the first page of a logical bitstream (bos)
  bool lastPage = headerType & 0x04;       // set: this is the last page of a logical bitstream (eos)

  (void)continuedPage;
  (void)lastPage;

  // log_w("firstPage %i, continuedPage %i, lastPage %i", firstPage, continuedPage, lastPage);

  if (firstPage)
    s_flacPageNr = 0;

  uint32_t headerSize = pageSegments + 27;

  *bytesLeft -= headerSize;
  s_flacCurrentFilePos += headerSize;
  return ERR_FLAC_NONE;  // no error
}

//----------------------------------------------------------------------------------------------------------------------------------------------------
vector<uint32_t> FlacDecoder::getMetadataBlockPicture()
{
  if (s_f_flacNewMetadataBlockPicture)
  {
    s_f_flacNewMetadataBlockPicture = false;
    return s_flacBlockPicItem;
  }
  if (s_flacBlockPicItem.size() > 0)
  {
    s_flacBlockPicItem.clear();
    s_flacBlockPicItem.shrink_to_fit();
  }
  return s_flacBlockPicItem;
}
//----------------------------------------------------------------------------------------------------------------------------------------------------
int32_t FlacDecoder::parseFirstPacket(uint8_t* inbuf, int16_t nBytes)
{  // 4.2.2. Identification header   https://xiph.org/flac/ogg_mapping.html

  int32_t ret = 0;
  int32_t idx = specialIndexOf(inbuf, "fLaC", nBytes);
  // log_i("idx %i, nBytes %i", idx, nBytes);
  if (idx >= 0)
  {  // FLAC signature found
    ret = idx + 4;
  }
  else
  {
    log_e("FLAC signature not found");
    ret = ERR_FLAC_DECODER_ASYNC;
  }
  return ret;
}
//----------------------------------------------------------------------------------------------------------------------------------------------------
int32_t FlacDecoder::parseMetaDataBlockHeader(uint8_t* inbuf, int16_t nBytes)
{
  int8_t ret = FLAC_PARSE_OGG_DONE;
  uint16_t pos = 0;
  int32_t blockLength = 0;
  uint16_t minBlocksize = 0;
  uint16_t maxBlocksize = 0;
  uint32_t minFrameSize = 0;
  uint32_t maxFrameSize = 0;
  uint32_t sampleRate = 0;
  uint32_t vendorLength = 0;
  uint32_t commemtStringLength = 0;
  uint32_t userCommentListLength = 0;
  uint8_t nrOfChannels = 0;
  uint8_t bitsPerSample = 0;
  uint64_t totalSamplesInStream = 0;
  uint8_t mdBlockHeader = 0;
  uint8_t blockType = 0;
  uint8_t bt = 0;
  char* vb[8] = {0};  // vorbis comment

  enum
  {
    streamInfo,
    padding,
    application,
    seekTable,
    vorbisComment,
    cueSheet,
    picture
  };

  while (true)
  {
    mdBlockHeader = *(inbuf + pos);
    s_f_lastMetaDataBlock = mdBlockHeader & 0b10000000;  // log_w("lastMdBlockFlag %i", s_f_lastMetaDataBlock);
    blockType = mdBlockHeader & 0b01111111;              // log_w("blockType %i", blockType);

    blockLength = *(inbuf + pos + 1) << 16;
    blockLength += *(inbuf + pos + 2) << 8;
    blockLength += *(inbuf + pos + 3);  // log_w("blockLength %i", blockLength);

    nBytes -= 4;
    pos += 4;

    switch (blockType)
    {
      case 0:
        bt = streamInfo;
        break;
      case 1:
        bt = padding;
        //  log_e("padding");
        return ERR_FLAC_NONE;
        break;
      case 2:
        bt = application;
        log_e("application");
        return ERR_FLAC_UNIMPLEMENTED;
        break;
      case 3:
        bt = seekTable;
        log_e("seekTable");
        return ERR_FLAC_UNIMPLEMENTED;
        break;
      case 4:
        bt = vorbisComment;
        break;
      case 5:
        bt = cueSheet;
        log_e("cueSheet");
        return ERR_FLAC_UNIMPLEMENTED;
        break;
      case 6:
        bt = picture;
        break;
      default:
        bt = streamInfo;
        // return ERR_FLAC_UNIMPLEMENTED;
        break;
    }

    switch (bt)
    {
      case streamInfo:
        minBlocksize += *(inbuf + pos + 0) << 8;
        minBlocksize += *(inbuf + pos + 1);
        maxBlocksize += *(inbuf + pos + 2) << 8;
        maxBlocksize += *(inbuf + pos + 3);
        // log_i("minBlocksize %i", minBlocksize);
        // log_i("maxBlocksize %i", maxBlocksize);
        FLACMetadataBlock->minblocksize = minBlocksize;
        FLACMetadataBlock->maxblocksize = maxBlocksize;

        if (maxBlocksize > s_maxBlocksize)
        {
          log_e("s_blocksize is too big");
          return ERR_FLAC_BLOCKSIZE_TOO_BIG;
        }

        minFrameSize = *(inbuf + pos + 4) << 16;
        minFrameSize += *(inbuf + pos + 5) << 8;
        minFrameSize += *(inbuf + pos + 6);
        maxFrameSize = *(inbuf + pos + 7) << 16;
        maxFrameSize += *(inbuf + pos + 8) << 8;
        maxFrameSize += *(inbuf + pos + 9);
        // log_i("minFrameSize %i", minFrameSize);
        // log_i("maxFrameSize %i", maxFrameSize);
        FLACMetadataBlock->minframesize = minFrameSize;
        FLACMetadataBlock->maxframesize = maxFrameSize;

        sampleRate = *(inbuf + pos + 10) << 12;
        sampleRate += *(inbuf + pos + 11) << 4;
        sampleRate += (*(inbuf + pos + 12) & 0xF0) >> 4;
        // log_i("sampleRate %i", sampleRate);
        FLACMetadataBlock->sampleRate = sampleRate;

        nrOfChannels = ((*(inbuf + pos + 12) & 0x0E) >> 1) + 1;
        // log_i("nrOfChannels %i", nrOfChannels);
        FLACMetadataBlock->numChannels = nrOfChannels;

        bitsPerSample = ((*(inbuf + pos + 12) & 0x01) << 4) +
            (((*(inbuf + pos + 13) & 0xF0) >> 4)) + 1;
        FLACMetadataBlock->bitsPerSample = bitsPerSample;

        totalSamplesInStream = (static_cast<uint64_t>(*(inbuf + pos + 13) & 0x0F) << 32) |
            (static_cast<uint64_t>(*(inbuf + pos + 14)) << 24) |
            (static_cast<uint64_t>(*(inbuf + pos + 15)) << 16) |
            (static_cast<uint64_t>(*(inbuf + pos + 16)) << 8) |
            static_cast<uint64_t>(*(inbuf + pos + 17));
        FLACMetadataBlock->totalSamples = totalSamplesInStream;

        // log_i("nBytes %i, blockLength %i", nBytes, blockLength);
        pos += blockLength;
        nBytes -= blockLength;
        if (ret == FLAC_PARSE_OGG_DONE)
          return ret;
        break;

      case vorbisComment:  // https://www.xiph.org/vorbis/doc/v-comment.html
        vendorLength = *(inbuf + pos + 3) << 24;
        vendorLength += *(inbuf + pos + 2) << 16;
        vendorLength += *(inbuf + pos + 1) << 8;
        vendorLength += *(inbuf + pos + 0);
        if (vendorLength > 1024)
        {
          log_e("vendorLength > 1024 bytes");
        }
        if (s_flacVendorString)
        {
          free(s_flacVendorString);
          s_flacVendorString = NULL;
        }
        s_flacVendorString = (char*)x_ps_calloc(vendorLength + 1, sizeof(char));
        if (s_flacVendorString)
          memcpy(s_flacVendorString, inbuf + pos + 4, vendorLength);
        // log_i("%s", s_flacVendorString);

        pos += 4 + vendorLength;
        userCommentListLength = *(inbuf + pos + 3) << 24;
        userCommentListLength += *(inbuf + pos + 2) << 16;
        userCommentListLength += *(inbuf + pos + 1) << 8;
        userCommentListLength += *(inbuf + pos + 0);

        pos += 4;
        commemtStringLength = 0;
        for (int32_t i = 0; i < userCommentListLength; i++)
        {
          commemtStringLength = *(inbuf + pos + 3) << 24;
          commemtStringLength += *(inbuf + pos + 2) << 16;
          commemtStringLength += *(inbuf + pos + 1) << 8;
          commemtStringLength += *(inbuf + pos + 0);

          if (commemtStringLength >= 6 &&
              ((specialIndexOf(inbuf + pos + 4, "TITLE", 6) == 0) || (specialIndexOf(inbuf + pos + 4, "title", 6) == 0)))
            vb[0] = x_ps_strndup((const char*)(inbuf + pos + 4 + 6), min((uint32_t)127, commemtStringLength - 6));
          else if (commemtStringLength >= 7 &&
                   ((specialIndexOf(inbuf + pos + 4, "ARTIST", 7) == 0) || (specialIndexOf(inbuf + pos + 4, "artist", 7) == 0)))
            vb[1] = x_ps_strndup((const char*)(inbuf + pos + 4 + 7), min((uint32_t)127, commemtStringLength - 7));
          else if (commemtStringLength >= 6 &&
                   ((specialIndexOf(inbuf + pos + 4, "GENRE", 6) == 0) || (specialIndexOf(inbuf + pos + 4, "genre", 6) == 0)))
            vb[2] = x_ps_strndup((const char*)(inbuf + pos + 4 + 6), min((uint32_t)127, commemtStringLength - 6));
          else if (commemtStringLength >= 6 &&
                   ((specialIndexOf(inbuf + pos + 4, "ALBUM", 6) == 0) || (specialIndexOf(inbuf + pos + 4, "album", 6) == 0)))
            vb[3] = x_ps_strndup((const char*)(inbuf + pos + 4 + 6), min((uint32_t)127, commemtStringLength - 6));
          else if (commemtStringLength >= 8 &&
                   ((specialIndexOf(inbuf + pos + 4, "COMMENT", 8) == 0) || (specialIndexOf(inbuf + pos + 4, "comment", 8) == 0)))
            vb[4] = x_ps_strndup((const char*)(inbuf + pos + 4 + 8), min((uint32_t)127, commemtStringLength - 8));
          else if (commemtStringLength >= 5 &&
                   ((specialIndexOf(inbuf + pos + 4, "DATE", 5) == 0) || (specialIndexOf(inbuf + pos + 4, "date", 5) == 0)))
            vb[5] = x_ps_strndup((const char*)(inbuf + pos + 4 + 5), min((uint32_t)127, commemtStringLength - 5));
          else if (commemtStringLength >= 12 &&
                   ((specialIndexOf(inbuf + pos + 4, "TRACKNUMBER", 12) == 0) || (specialIndexOf(inbuf + pos + 4, "tracknumber", 12) == 0)))
            vb[6] = x_ps_strndup((const char*)(inbuf + pos + 4 + 12), min((uint32_t)127, commemtStringLength - 12));
          else if (commemtStringLength >= 23 &&
                   ((specialIndexOf(inbuf + pos + 4, "METADATA_BLOCK_PICTURE", 23) == 0) || (specialIndexOf(inbuf + pos + 4, "metadata_block_picture", 23) == 0)))
          {
            s_flacBlockPicLen = commemtStringLength - 23;
            s_flacBlockPicPos = s_flacCurrentFilePos + pos + 4 + 23;
            s_flacBlockPicLenUntilFrameEnd = nBytes - (pos + 23);
            if (s_flacBlockPicLen < s_flacBlockPicLenUntilFrameEnd)
              s_flacBlockPicLenUntilFrameEnd = s_flacBlockPicLen;
            s_flacRemainBlockPicLen = s_flacBlockPicLen - s_flacBlockPicLenUntilFrameEnd;
            if (s_flacRemainBlockPicLen <= 0)
              s_f_lastMetaDataBlock = true;  // exeption:: goto audiopage after commemt if lastMetaDataFlag is not set
            if (s_flacBlockPicLen)
            {
              s_flacBlockPicItem.clear();
              s_flacBlockPicItem.shrink_to_fit();
              s_flacBlockPicItem.push_back(s_flacBlockPicPos);
              s_flacBlockPicItem.push_back(s_flacBlockPicLenUntilFrameEnd);
            }
          }
          pos += 4 + commemtStringLength;
          // log_i("nBytes %i, pos %i, commemtStringLength %i", nBytes, pos, commemtStringLength);
        }
        memset(s_flacStreamTitle, 0, 256);
        if (vb[1] && vb[0])
        {  // artist and title
          strcpy(s_flacStreamTitle, vb[1]);
          strcat(s_flacStreamTitle, " - ");
          strcat(s_flacStreamTitle, vb[0]);
          s_f_flacNewStreamtitle = true;
        }
        else if (vb[1])
        {
          strcpy(s_flacStreamTitle, vb[1]);
          s_f_flacNewStreamtitle = true;
        }
        else if (vb[0])
        {
          strcpy(s_flacStreamTitle, vb[0]);
          s_f_flacNewStreamtitle = true;
        }
        for (int32_t i = 0; i < 8; i++)
        {
          if (vb[i])
          {
            free(vb[i]);
            vb[i] = NULL;
          }
        }

        if (!s_flacBlockPicLen && s_flacSegmTableVec.size() == 1)
          s_f_lastMetaDataBlock = true;  // exeption:: goto audiopage after commemt if lastMetaDataFlag is not set
        if (ret == FLAC_PARSE_OGG_DONE)
          return ret;
        break;

      case picture:
        if (ret == FLAC_PARSE_OGG_DONE)
          return ret;
        break;

      default:
        return ret;
        break;
    }
  }
  return 0;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decode(uint8_t* inbuf, int32_t* bytesLeft, int16_t* outbuf)
{  //  MAIN LOOP

  int32_t ret = 0;
  uint32_t segmLen = 0;

  if (s_f_flacFirstCall)
  {  // determine if ogg or flag
    s_f_flacFirstCall = false;
    s_nBytes = 0;
    segmLenTmp = 0;
    if (specialIndexOf(inbuf, "OggS", 5) == 0)
    {
      s_f_oggWrapper = true;
      s_f_flacParseOgg = true;
    }
  }

  if (s_f_oggWrapper)
  {
    if (segmLenTmp)
    {  // can't skip more than 16K
      if (segmLenTmp > FLAC_MAX_BLOCKSIZE)
      {
        s_flacCurrentFilePos += FLAC_MAX_BLOCKSIZE;
        *bytesLeft -= FLAC_MAX_BLOCKSIZE;
        segmLenTmp -= FLAC_MAX_BLOCKSIZE;
      }
      else
      {
        s_flacCurrentFilePos += segmLenTmp;
        *bytesLeft -= segmLenTmp;
        segmLenTmp = 0;
      }
      return FLAC_PARSE_OGG_DONE;
    }

    if (s_nBytes > 0)
    {
      int16_t diff = s_nBytes;
      if (s_flacAudioDataStart == 0)
      {
        s_flacAudioDataStart = s_flacCurrentFilePos;
      }
      ret = decodeNative(inbuf, &s_nBytes, outbuf);
      diff -= s_nBytes;
      s_flacCurrentFilePos += diff;
      *bytesLeft -= diff;
      return ret;
    }
    if (s_nBytes < 0)
    {
      return ERR_FLAC_DECODER_ASYNC;
    }

    if (s_f_flacParseOgg == true)
    {
      s_f_flacParseOgg = false;
      ret = parseOGG(inbuf, bytesLeft);
      if (ret == ERR_FLAC_NONE)
        return FLAC_PARSE_OGG_DONE;  // ok
      else
        return ret;  // error
    }
    //-------------------------------------------------------
    if (!s_flacSegmTableVec.size())
      log_e("size is 0");
    segmLen = s_flacSegmTableVec.back();
    s_flacSegmTableVec.pop_back();
    if (!s_flacSegmTableVec.size())
      s_f_flacParseOgg = true;
    //-------------------------------------------------------

    if (s_flacRemainBlockPicLen <= 0 && !s_f_flacNewMetadataBlockPicture)
    {
      if (s_flacBlockPicItem.size() > 0)
      {  // get blockpic data
        // log_i("---------------------------------------------------------------------------");
        // log_i("metadata blockpic found at pos %i, size %i bytes", s_flacBlockPicPos, s_flacBlockPicLen);
        // for(int32_t i = 0; i < s_flacBlockPicItem.size(); i += 2) { log_i("segment %02i, pos %07i, len %05i", i / 2, s_flacBlockPicItem[i], s_flacBlockPicItem[i + 1]); }
        // log_i("---------------------------------------------------------------------------");
        s_f_flacNewMetadataBlockPicture = true;
      }
    }

    switch (s_flacPageNr)
    {
      case 0:
        ret = parseFirstPacket(inbuf, segmLen);
        if (ret == segmLen)
        {
          s_flacPageNr = 1;
          ret = FLAC_PARSE_OGG_DONE;
          break;
        }
        if (ret < 0)
        {  // fLaC signature not found
          break;
        }
        if (ret < segmLen)
        {
          segmLen -= ret;
          *bytesLeft -= ret;
          s_flacCurrentFilePos += ret;
          inbuf += ret;
          s_flacPageNr = 1;
        } /* fallthrough */
      case 1:
        if (s_flacRemainBlockPicLen > 0)
        {
          s_flacRemainBlockPicLen -= segmLen;
          // log_i("s_flacCurrentFilePos %i, len %i, s_flacRemainBlockPicLen %i", s_flacCurrentFilePos, segmLen, s_flacRemainBlockPicLen);
          s_flacBlockPicItem.push_back(s_flacCurrentFilePos);
          s_flacBlockPicItem.push_back(segmLen);
          if (s_flacRemainBlockPicLen <= 0)
          {
            s_flacPageNr = 2;
          }
          ret = FLAC_PARSE_OGG_DONE;
          break;
        }
        ret = parseMetaDataBlockHeader(inbuf, segmLen);
        if (s_f_lastMetaDataBlock)
          s_flacPageNr = 2;
        break;
      case 2:
        s_nBytes = segmLen;
        return FLAC_PARSE_OGG_DONE;
        break;
    }
    if (segmLen > FLAC_MAX_BLOCKSIZE)
    {
      segmLenTmp = segmLen;
      return FLAC_PARSE_OGG_DONE;
    }
    *bytesLeft -= segmLen;
    s_flacCurrentFilePos += segmLen;
    return ret;
  }
  ret = decodeNative(inbuf, bytesLeft, outbuf);
  return ret;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeNative(uint8_t* inbuf, int32_t* bytesLeft, int16_t* outbuf)
{
  int32_t bl = *bytesLeft;

  if (s_flacStatus != OUT_SAMPLES)
  {
    s_rIndex = 0;
    s_flacInptr = inbuf;
  }

  while (s_flacStatus == DECODE_FRAME)
  {  // Read a ton of header fields, and ignore most of them
    int32_t ret = decodeFrame(inbuf, bytesLeft);
    if (ret != 0)
      return ret;
    if (*bytesLeft < FLAC_MAX_BLOCKSIZE)
      return FLAC_DECODE_FRAMES_LOOP;  // need more data
    sbl += bl - *bytesLeft;
  }

  if (s_flacStatus == DECODE_SUBFRAMES)
  {
    // Decode each channel's subframe, then skip footer
    int32_t ret = decodeSubframes(bytesLeft);
    if (ret != 0)
      return ret;
    s_flacStatus = OUT_SAMPLES;
    sbl += bl - *bytesLeft;
  }

  if (s_flacStatus == OUT_SAMPLES)
  {  // Write the decoded samples
    // blocksize can be much greater than outbuff, so we can't stuff all in once
    // therefore we need often more than one loop (split outputblock into pieces)
    uint32_t blockSize;
    if (s_numOfOutSamples < s_flacOutBuffSize + s_offset)
      blockSize = s_numOfOutSamples - s_offset;
    else
      blockSize = s_flacOutBuffSize;

    const uint8_t num_channels = FLACMetadataBlock->numChannels;
    const uint8_t shift8 = (FLACMetadataBlock->bitsPerSample == 8) ? 8 : 0;
    if (num_channels == 2)
    {
      const int32_t* left = s_samplesBuffer[0] + s_offset;
      const int32_t* right = s_samplesBuffer[1] + s_offset;
      for (uint32_t i = 0; i < blockSize; i++)
      {
        outbuf[2 * i] = static_cast<int16_t>(left[i] << shift8);
        outbuf[2 * i + 1] = static_cast<int16_t>(right[i] << shift8);
      }
    }
    else
    {
      const int32_t* mono = s_samplesBuffer[0] + s_offset;
      for (uint32_t i = 0; i < blockSize; i++)
        outbuf[i] = static_cast<int16_t>(mono[i] << shift8);
    }

    s_flacValidSamples = blockSize * num_channels;
    s_offset += blockSize;
    if (sbl > 0)
    {
      s_flacCompressionRatio = static_cast<float>(s_flacValidSamples * 2) / static_cast<float>(sbl);
      sbl = 0;
      if (s_flacCompressionRatio > 0.0f)
      {
        s_flacBitrate = static_cast<uint32_t>(
            (FLACMetadataBlock->sampleRate * FLACMetadataBlock->bitsPerSample * num_channels) / s_flacCompressionRatio);
      }
    }
    if (s_offset != s_numOfOutSamples)
      return GIVE_NEXT_LOOP;
    if (s_offset > s_numOfOutSamples)
    {
      log_e("offset has a wrong value");
    }
    s_offset = 0;
  }

  alignToByte();
  readUint(16, bytesLeft);

  //    s_flacCompressionRatio = (float)m_bytesDecoded / (float)s_numOfOutSamples * FLACMetadataBlock->numChannels * (16/8);
  //    log_i("s_flacCompressionRatio % f", s_flacCompressionRatio);
  s_flacStatus = DECODE_FRAME;
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeFrame(uint8_t* inbuf, int32_t* bytesLeft)
{
  if (specialIndexOf(inbuf, "OggS", *bytesLeft) == 0)
  {  // async? => new sync is OggS => reset and decode (not page 0 or 1)
    reset();
    s_flacPageNr = 2;
    return OGG_SYNC_FOUND;
  }
  readUint(14 + 1, bytesLeft);  // synccode + reserved bit
  FLACFrameHeader->blockingStrategy = readUint(1, bytesLeft);
  FLACFrameHeader->blockSizeCode = readUint(4, bytesLeft);
  FLACFrameHeader->sampleRateCode = readUint(4, bytesLeft);
  FLACFrameHeader->chanAsgn = readUint(4, bytesLeft);
  FLACFrameHeader->sampleSizeCode = readUint(3, bytesLeft);
  if (!FLACMetadataBlock->numChannels)
  {
    if (FLACFrameHeader->chanAsgn == 0)
      FLACMetadataBlock->numChannels = 1;
    else if (FLACFrameHeader->chanAsgn == 1 || (FLACFrameHeader->chanAsgn >= 8 && FLACFrameHeader->chanAsgn <= 10))
      FLACMetadataBlock->numChannels = 2;
  }
  if (FLACMetadataBlock->numChannels < 1)
    return ERR_FLAC_UNKNOWN_CHANNEL_ASSIGNMENT;
  if (!FLACMetadataBlock->bitsPerSample)
  {
    static constexpr uint8_t SAMPLE_SIZES[8] = {0, 8, 12, 0, 16, 20, 24, 0};
    FLACMetadataBlock->bitsPerSample = SAMPLE_SIZES[FLACFrameHeader->sampleSizeCode & 7];
  }
  if (FLACMetadataBlock->bitsPerSample > 16)
    return ERR_FLAC_BITS_PER_SAMPLE_TOO_BIG;
  if (FLACMetadataBlock->bitsPerSample < 8)
    return ERR_FLAC_BITS_PER_SAMPLE_UNKNOWN;
  if (!FLACMetadataBlock->sampleRate && FLACFrameHeader->sampleRateCode >= 1 && FLACFrameHeader->sampleRateCode <= 11)
  {
    static constexpr uint32_t SAMPLE_RATES[12] = {
        0, 88200, 176400, 192000, 8000, 16000, 22050, 24000, 32000, 44100, 48000, 96000};
    FLACMetadataBlock->sampleRate = SAMPLE_RATES[FLACFrameHeader->sampleRateCode];
  }
  readUint(1, bytesLeft);
  const uint32_t first_byte = readUint(8, bytesLeft);
  const uint32_t inv_first = ~(first_byte << 24);
  const int32_t extra_bytes = inv_first ? (__builtin_clz(inv_first) - 1) : 7;
  for (int32_t i = 0; i < extra_bytes; i++)
    readUint(8, bytesLeft);
  s_numOfOutSamples = 0;
  if (FLACFrameHeader->blockSizeCode == 1)
    s_numOfOutSamples = 192;
  else if (2 <= FLACFrameHeader->blockSizeCode && FLACFrameHeader->blockSizeCode <= 5)
    s_numOfOutSamples = 576 << (FLACFrameHeader->blockSizeCode - 2);
  else if (FLACFrameHeader->blockSizeCode == 6)
    s_numOfOutSamples = readUint(8, bytesLeft) + 1;
  else if (FLACFrameHeader->blockSizeCode == 7)
    s_numOfOutSamples = readUint(16, bytesLeft) + 1;
  else if (8 <= FLACFrameHeader->blockSizeCode && FLACFrameHeader->blockSizeCode <= 15)
    s_numOfOutSamples = 256 << (FLACFrameHeader->blockSizeCode - 8);
  else
    return ERR_FLAC_RESERVED_BLOCKSIZE_UNSUPPORTED;

  if (s_numOfOutSamples > FLAC_MAX_OUTBUFFSIZE)
  {
    log_e("Error: blockSizeOut too big ,%i bytes", s_numOfOutSamples);
    return ERR_FLAC_BLOCKSIZE_TOO_BIG;
  }
  if (FLACFrameHeader->sampleRateCode == 12)
  {
    const uint32_t sr = readUint(8, bytesLeft) * 1000u;
    if (!FLACMetadataBlock->sampleRate)
      FLACMetadataBlock->sampleRate = sr;
  }
  else if (FLACFrameHeader->sampleRateCode == 13)
  {
    const uint32_t sr = readUint(16, bytesLeft);
    if (!FLACMetadataBlock->sampleRate)
      FLACMetadataBlock->sampleRate = sr;
  }
  else if (FLACFrameHeader->sampleRateCode == 14)
  {
    const uint32_t sr = readUint(16, bytesLeft) * 10u;
    if (!FLACMetadataBlock->sampleRate)
      FLACMetadataBlock->sampleRate = sr;
  }
  readUint(8, bytesLeft);
  if (s_f_bitReaderError)
    return ERR_FLAC_BITREADER_UNDERFLOW;
  s_flacStatus = DECODE_SUBFRAMES;
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
uint32_t FlacDecoder::getOutputSamps()
{
  uint32_t vs = s_flacValidSamples;
  s_flacValidSamples = 0;
  return vs;
}
//----------------------------------------------------------------------------------------------------------------------
uint64_t FlacDecoder::getTotoalSamplesInStream()
{
  if (!FLACMetadataBlock)
    return 0;
  return FLACMetadataBlock->totalSamples;
}
//----------------------------------------------------------------------------------------------------------------------
uint8_t FlacDecoder::getBitsPerSample()
{
  if (!FLACMetadataBlock)
    return 0;
  return FLACMetadataBlock->bitsPerSample;
}
//----------------------------------------------------------------------------------------------------------------------
uint8_t FlacDecoder::getChannels()
{
  if (!FLACMetadataBlock)
    return 0;
  return FLACMetadataBlock->numChannels;
}
//----------------------------------------------------------------------------------------------------------------------
uint32_t FlacDecoder::getSampRate()
{
  if (!FLACMetadataBlock)
    return 0;
  return FLACMetadataBlock->sampleRate;
}
//----------------------------------------------------------------------------------------------------------------------
uint32_t FlacDecoder::getBitRate()
{
  return s_flacBitrate;
}
//----------------------------------------------------------------------------------------------------------------------
uint32_t FlacDecoder::getAudioDataStart()
{
  return s_flacAudioDataStart;
}
//----------------------------------------------------------------------------------------------------------------------
uint32_t FlacDecoder::getAudioFileDuration()
{
  if (getSampRate())
  {                                                             // DIV0
    uint32_t afd = getTotoalSamplesInStream() / getSampRate();  // AudioFileDuration
    return afd;
  }
  return 0;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeSubframes(int32_t* bytesLeft)
{
  if (FLACFrameHeader->chanAsgn <= 7)
  {
    for (int32_t ch = 0; ch < FLACMetadataBlock->numChannels; ch++)
    {
      const int8_t ret = decodeSubframe(FLACMetadataBlock->bitsPerSample, ch, bytesLeft);
      if (ret != ERR_FLAC_NONE)
        return ret;
    }
  }
  else if (8 <= FLACFrameHeader->chanAsgn && FLACFrameHeader->chanAsgn <= 10)
  {
    int8_t ret = decodeSubframe(FLACMetadataBlock->bitsPerSample + (FLACFrameHeader->chanAsgn == 9 ? 1 : 0), 0, bytesLeft);
    if (ret != ERR_FLAC_NONE)
      return ret;
    ret = decodeSubframe(FLACMetadataBlock->bitsPerSample + (FLACFrameHeader->chanAsgn == 9 ? 0 : 1), 1, bytesLeft);
    if (ret != ERR_FLAC_NONE)
      return ret;

    int32_t* left = s_samplesBuffer[0];
    int32_t* right = s_samplesBuffer[1];
    if (FLACFrameHeader->chanAsgn == 8)
    {
      for (int32_t i = 0; i < s_numOfOutSamples; i++)
        right[i] = left[i] - right[i];
    }
    else if (FLACFrameHeader->chanAsgn == 9)
    {
      for (int32_t i = 0; i < s_numOfOutSamples; i++)
        left[i] += right[i];
    }
    else
    {
      for (int32_t i = 0; i < s_numOfOutSamples; i++)
      {
        const int32_t side = right[i];
        const int32_t r = left[i] - (side >> 1);
        right[i] = r;
        left[i] = r + side;
      }
    }
  }
  else
  {
    log_e("Reserved channel assignment, %i", FLACFrameHeader->chanAsgn);
    return ERR_FLAC_RESERVED_CHANNEL_ASSIGNMENT;
  }
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeSubframe(uint8_t sampleDepth, uint8_t ch, int32_t* bytesLeft)
{
  int8_t ret = 0;
  readUint(1, bytesLeft);                 // Zero bit padding, to prevent sync-fooling string of 1s
  uint8_t type = readUint(6, bytesLeft);  // Subframe type

  int32_t shift = readUint(1, bytesLeft);  // Wasted bits-per-sample flag
  if (shift == 1)
  {
    while (readUint(1, bytesLeft) == 0)
    {
      if (s_f_bitReaderError)
        return ERR_FLAC_BITREADER_UNDERFLOW;
      shift++;
      if (shift >= sampleDepth)
        return ERR_FLAC_BITS_PER_SAMPLE_UNKNOWN;
    }
  }
  if (s_f_bitReaderError)
    return ERR_FLAC_BITREADER_UNDERFLOW;
  if (shift >= sampleDepth)
    return ERR_FLAC_BITS_PER_SAMPLE_UNKNOWN;

  sampleDepth -= shift;
  int32_t* samples = s_samplesBuffer[ch];

  if (type == 0)
  {                                                     // Constant coding
    int32_t s = readSignedInt(sampleDepth, bytesLeft);  // SUBFRAME_CONSTANT
    for (int32_t i = 0; i < s_numOfOutSamples; i++)
      samples[i] = s;
  }
  else if (type == 1)
  {  // Verbatim coding
    for (int32_t i = 0; i < s_numOfOutSamples; i++)
      samples[i] = readSignedInt(sampleDepth, bytesLeft);  // SUBFRAME_VERBATIM
  }
  else if (8 <= type && type <= 12)
  {
    ret = decodeFixedPredictionSubframe(type - 8, sampleDepth, ch, bytesLeft);  // SUBFRAME_FIXED
    if (ret)
      return ret;
  }
  else if (32 <= type && type <= 63)
  {
    ret = decodeLinearPredictiveCodingSubframe(type - 31, sampleDepth, ch, bytesLeft);  // SUBFRAME_LPC
    if (ret)
      return ret;
  }
  else
  {
    return ERR_FLAC_RESERVED_SUB_TYPE;
  }
  if (s_f_bitReaderError)
    return ERR_FLAC_BITREADER_UNDERFLOW;
  if (shift > 0)
  {
    for (int32_t i = 0; i < s_numOfOutSamples; i++)
      samples[i] <<= shift;
  }
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeFixedPredictionSubframe(uint8_t predOrder, uint8_t sampleDepth, uint8_t ch, int32_t* bytesLeft)
{  // SUBFRAME_FIXED
  if (predOrder > 4)
    return ERR_FLAC_PREORDER_TOO_BIG;

  for (uint8_t i = 0; i < predOrder; i++)
    s_samplesBuffer[ch][i] = readSignedInt(sampleDepth, bytesLeft);  // Unencoded warm-up samples
  const int8_t ret = decodeResiduals(predOrder, ch, bytesLeft);
  if (ret)
    return ret;

  static constexpr int32_t FIXED_COEFS[5][4] = {
      {0, 0, 0, 0},
      {1, 0, 0, 0},
      {2, -1, 0, 0},
      {3, -3, 1, 0},
      {4, -6, 4, -1}};
  _lpc_order = predOrder;
  for (uint8_t i = 0; i < predOrder; i++)
    _lpc_coefs[i] = FIXED_COEFS[predOrder][i];

  restoreLinearPrediction(ch, 0);
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeLinearPredictiveCodingSubframe(int32_t lpcOrder, int32_t sampleDepth, uint8_t ch, int32_t* bytesLeft)
{
  for (int32_t i = 0; i < lpcOrder; i++)
    s_samplesBuffer[ch][i] = readSignedInt(sampleDepth, bytesLeft);

  const int32_t precision = readUint(4, bytesLeft) + 1;  // 1111 (precision == 16) is invalid per RFC 9639
  if (precision >= 16)
    return ERR_FLAC_RESERVED_SUB_TYPE;

  const int32_t shift = readSignedInt(5, bytesLeft);
  if (shift < 0)
    return ERR_FLAC_RESERVED_SUB_TYPE;

  _lpc_order = static_cast<uint8_t>(lpcOrder);
  for (int32_t i = 0; i < lpcOrder; i++)
    _lpc_coefs[i] = readSignedInt(precision, bytesLeft);

  const int8_t ret = decodeResiduals(static_cast<uint8_t>(lpcOrder), ch, bytesLeft);
  if (ret)
    return ret;

  restoreLinearPrediction(ch, static_cast<uint8_t>(shift));
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
int8_t FlacDecoder::decodeResiduals(uint8_t warmup, uint8_t ch, int32_t* bytesLeft)
{
  const int32_t method = readUint(2, bytesLeft);
  if (method >= 2)
    return ERR_FLAC_RESERVED_RESIDUAL_CODING;

  const uint8_t paramBits = method == 0 ? 4 : 5;
  const int32_t escapeParam = (method == 0 ? 0xF : 0x1F);
  const int32_t partitionOrder = readUint(4, bytesLeft);
  const int32_t numPartitions = 1 << partitionOrder;

  if (s_numOfOutSamples % numPartitions != 0)
    return ERR_FLAC_WRONG_RICE_PARTITION_NR;

  const int32_t partitionSize = s_numOfOutSamples / numPartitions;
  if (partitionSize < warmup)
    return ERR_FLAC_WRONG_RICE_PARTITION_NR;

  int32_t* samples = s_samplesBuffer[ch];
  for (int32_t i = 0; i < numPartitions; i++)
  {
    const int32_t start = i * partitionSize + (i == 0 ? warmup : 0);
    const int32_t end = (i + 1) * partitionSize;

    const int32_t param = readUint(paramBits, bytesLeft);
    if (param < escapeParam)
    {
      for (int32_t j = start; j < end; j++)
      {
        if (s_f_bitReaderError)
          return ERR_FLAC_BITREADER_UNDERFLOW;
        samples[j] = readRiceSignedInt(param, bytesLeft);
      }
    }
    else
    {
      const int32_t numBits = readUint(5, bytesLeft);
      for (int32_t j = start; j < end; j++)
      {
        if (s_f_bitReaderError)
          return ERR_FLAC_BITREADER_UNDERFLOW;
        samples[j] = readSignedInt(numBits, bytesLeft);
      }
    }
  }
  if (s_f_bitReaderError)
    return ERR_FLAC_BITREADER_UNDERFLOW;
  return ERR_FLAC_NONE;
}
//----------------------------------------------------------------------------------------------------------------------
void FlacDecoder::restoreLinearPrediction(uint8_t ch, uint8_t shift)
{
  int32_t* samples = s_samplesBuffer[ch];
  const int32_t order = _lpc_order;
  for (int32_t i = order; i < s_numOfOutSamples; i++)
  {
    int64_t sum = 0;
    for (int32_t j = 0; j < order; j++)
      sum += static_cast<int64_t>(samples[i - 1 - j]) * _lpc_coefs[j];
    samples[i] += static_cast<int32_t>(sum >> shift);
  }
}
//----------------------------------------------------------------------------------------------------------------------
int32_t FlacDecoder::specialIndexOf(uint8_t* base, const char* str, int32_t baselen, bool exact)
{
  const size_t len = strlen(str) + (exact ? 1 : 0);
  if (baselen < 0 || len > static_cast<size_t>(baselen))
    return -1;
  if (len == 0)
    return 0;

  const uint8_t first = static_cast<uint8_t>(str[0]);
  const size_t last = static_cast<size_t>(baselen) - len;
  for (size_t i = 0; i <= last; ++i)
  {
    if (base[i] == first && memcmp(base + i, str, len) == 0)
      return static_cast<int32_t>(i);
  }
  return -1;
}
//----------------------------------------------------------------------------------------------------------------------
char* FlacDecoder::x_ps_calloc(uint16_t len, uint8_t size)
{
  char* ps_str = NULL;
  if (psramFound())
    ps_str = (char*)ps_calloc(len, size);
  if (!ps_str)
    ps_str = (char*)calloc(len, size);
  return ps_str;
}
//----------------------------------------------------------------------------------------------------------------------
char* FlacDecoder::x_ps_strndup(const char* str, uint16_t n)
{
  char* ps_str = x_ps_calloc(n + 1, sizeof(char));
  if (ps_str)
    strncpy(ps_str, str, n);
  return ps_str;
}
//----------------------------------------------------------------------------------------------------------------------
