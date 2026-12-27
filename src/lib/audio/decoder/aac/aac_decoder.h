/*
 *  aac_decoder.h
 *  faad2 - ESP32 adaptation
 *  Created on: 12.09.2023
 *  Updated on: 13.08.2024
 */

#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "libfaad/neaacdec.h"

class AacDecoder
{
public:
  ~AacDecoder()
  {
    freeBuffers();
  }

  bool isInit();
  bool allocateBuffers();
  void freeBuffers();
  uint8_t getFormat();
  uint8_t getParametricStereo();
  uint8_t getSBR();
  int findSyncWord(uint8_t* buf, int nBytes);
  int setRawBlockParams(int nChans, int sampRateCore, int profile);
  int16_t getOutputSamps();
  int getBitrate();
  int getChannels();
  int getSampRate();
  int getBitsPerSample();
  int decode(uint8_t* inbuf, int32_t* bytesLeft, short* outbuf);
  const char* getErrorMessage(int8_t err);

private:
  NeAACDecHandle hAac{nullptr};
  NeAACDecConfigurationPtr conf{nullptr};
  NeAACDecFrameInfo frameInfo{};

  float compressionRatio = 1.0f;
  uint32_t aacSamplerate = 0;
  uint16_t validSamples = 0;
  static constexpr uint8_t SYNCWORDH = 0xff; /* 12-bit syncword */
  static constexpr uint8_t SYNCWORDL = 0xf0;
  uint8_t aacChannels = 0;
  uint8_t aacProfile = 0;
  bool f_decoderIsInit = false;
  bool f_firstCall = false;
  bool f_setRaWBlockParams = false;
};
