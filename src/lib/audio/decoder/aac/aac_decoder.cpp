/*
 *  aac_decoder.cpp
 *  faad2 - ESP32 adaptation
 *  Created on: 12.09.2023
 *  Updated on: 14.01.2025
 */

#include "aac_decoder.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>


//----------------------------------------------------------------------------------------------------------------------
bool AacDecoder::isInit()
{
  return f_decoderIsInit;
}
//----------------------------------------------------------------------------------------------------------------------
bool AacDecoder::allocateBuffers()
{
  if (!hAac)
    hAac = NeAACDecOpen();
  if (!hAac)
  {
    conf = nullptr;
    f_decoderIsInit = false;
    return false;
  }

  conf = NeAACDecGetCurrentConfiguration(hAac);
  f_decoderIsInit = (conf != nullptr);
  f_firstCall = false;
  f_setRaWBlockParams = false;
  return f_decoderIsInit;
}
//----------------------------------------------------------------------------------------------------------------------
void AacDecoder::freeBuffers()
{
  if (hAac)
  {
    NeAACDecClose(hAac);
    hAac = nullptr;
  }
  conf = nullptr;
  f_decoderIsInit = false;
  f_firstCall = false;
  f_setRaWBlockParams = false;
}
//----------------------------------------------------------------------------------------------------------------------
uint8_t AacDecoder::getFormat()
{
  return frameInfo.header_type;  // RAW        0 /* No header */
                                 // ADIF       1 /* single ADIF header at the beginning of the file */
                                 // ADTS       2 /* ADTS header at the beginning of each frame */
}
//----------------------------------------------------------------------------------------------------------------------
uint8_t AacDecoder::getSBR()
{
  return frameInfo.sbr;  // NO_SBR           0 /* no SBR used in this file */
                         // SBR_UPSAMPLED    1 /* upsampled SBR used */
                         // SBR_DOWNSAMPLED  2 /* downsampled SBR used */
                         // NO_SBR_UPSAMPLED 3 /* no SBR used, but file is upsampled by a factor 2 anyway */
}
//----------------------------------------------------------------------------------------------------------------------
uint8_t AacDecoder::getParametricStereo()
{  // not used (0) or used (1)
   //    log_w("frameInfo.ps %i", frameInfo.isPS);
  return frameInfo.isPS;
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::findSyncWord(uint8_t* buf, int nBytes)
{
  static constexpr int MIN_ADTS_HEADER_SIZE = 7;
  if (!buf || nBytes < MIN_ADTS_HEADER_SIZE)
    return -1;

  const int limit = nBytes - MIN_ADTS_HEADER_SIZE;
  for (int i = 0; i <= limit; i++)
  {
    if (buf[i] != SYNCWORDH || (buf[i + 1] & SYNCWORDL) != SYNCWORDL)
      continue;

    // Layer (bits 14-15) must be 00 per ISO/IEC 14496-3 Table 1.A.6
    if ((buf[i + 1] & 0x06) != 0x00)
      continue;

    // Sampling Frequency Index (bits 18-21) must be 0..12
    const uint8_t sampling_frequency_index = (buf[i + 2] & 0x3C) >> 2;
    if (sampling_frequency_index > 12)
      continue;

    // Frame length (bits 30-42) must be at least header size
    const int frame_length = ((buf[i + 3] & 0x03) << 11) | (buf[i + 4] << 3) | ((buf[i + 5] & 0xE0) >> 5);
    if (frame_length < MIN_ADTS_HEADER_SIZE)
      continue;

    // Verify next syncword when within buffer bounds
    if (i + frame_length + 2 <= nBytes)
    {
      if (buf[i + frame_length] == SYNCWORDH && (buf[i + frame_length + 1] & SYNCWORDL) == SYNCWORDL)
        return i;
    }
  }

  return -1;
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::setRawBlockParams(int nChans, int sampRateCore, int profile)
{
  f_setRaWBlockParams = true;
  aacChannels = nChans;                    // 1: Mono, 2: Stereo
  aacSamplerate = (uint32_t)sampRateCore;  // 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000
  aacProfile = profile;                    // 1: AAC Main, 2: AAC LC (Low Complexity), 3: AAC SSR (Scalable Sample Rate), 4: AAC LTP (Long Term Prediction)
  return 0;
}
//----------------------------------------------------------------------------------------------------------------------
int16_t AacDecoder::getOutputSamps()
{
  return validSamples;
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::getBitrate()
{
  if (compressionRatio <= 0.0f)
    return 0;

  const uint32_t br = getBitsPerSample() * getChannels() * getSampRate();
  return static_cast<int>(br / compressionRatio);
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::getChannels()
{
  return aacChannels;
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::getSampRate()
{
  return aacSamplerate;
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::getBitsPerSample()
{
  return 16;
}
//----------------------------------------------------------------------------------------------------------------------
static void createAudioSpecificConfig(uint8_t* config, uint8_t audioObjectType, uint8_t samplingFrequencyIndex, uint8_t channelConfiguration)
{
  config[0] = (audioObjectType << 3) | (samplingFrequencyIndex >> 1);
  config[1] = (samplingFrequencyIndex << 7) | (channelConfiguration << 3);
}
//----------------------------------------------------------------------------------------------------------------------
int AacDecoder::decode(uint8_t* inbuf, int32_t* bytesLeft, short* outbuf)
{
  if (!f_decoderIsInit || !hAac || !inbuf || !bytesLeft || !outbuf)
    return -1;

  uint8_t* ob = (uint8_t*)outbuf;
  if (!f_firstCall)
  {
    if (f_setRaWBlockParams)
    {  // set raw AAC values, e.g. for M4A config.
      f_setRaWBlockParams = false;
      conf->defSampleRate = aacSamplerate;
      conf->outputFormat = FAAD_FMT_16BIT;
      conf->useOldADTSFormat = 1;
      conf->defObjectType = 2;
      NeAACDecSetConfiguration(hAac, conf);

      uint8_t specificInfo[2];
      createAudioSpecificConfig(specificInfo, aacProfile, get_sr_index(aacSamplerate), aacChannels);
      const int8_t err = NeAACDecInit2(hAac, specificInfo, 2, &aacSamplerate, &aacChannels);
      if (err < 0)
        return err;
    }
    else
    {
      NeAACDecSetConfiguration(hAac, conf);
      const long consumed = NeAACDecInit(hAac, inbuf, *bytesLeft, &aacSamplerate, &aacChannels);
      if (consumed < 0)
        return static_cast<int>(consumed);

      if (consumed > 0 && consumed <= *bytesLeft)
      {
        inbuf += consumed;
        *bytesLeft -= static_cast<int32_t>(consumed);
      }
    }
    f_firstCall = true;
  }

  NeAACDecDecode2(hAac, &frameInfo, inbuf, *bytesLeft, (void**)&ob, 2048 * 2 * sizeof(int16_t));
  *bytesLeft -= frameInfo.bytesconsumed;
  validSamples = frameInfo.samples;
  const int8_t err = 0 - frameInfo.error;
  if (frameInfo.bytesconsumed > 0 && frameInfo.samples > 0)
    compressionRatio = static_cast<float>(frameInfo.samples * 2) / static_cast<float>(frameInfo.bytesconsumed);
  return err;
}
//----------------------------------------------------------------------------------------------------------------------
const char* AacDecoder::getErrorMessage(int8_t err)
{
  return NeAACDecGetErrorMessage(abs(err));
}
//----------------------------------------------------------------------------------------------------------------------
