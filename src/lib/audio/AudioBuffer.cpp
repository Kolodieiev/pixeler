#include "Audio.h"

AudioBuffer::AudioBuffer(size_t maxBlockSize)
{
  if (maxBlockSize)
  {
    m_resBuffSizeRAM = maxBlockSize;
    m_maxBlockSize = maxBlockSize;
  }
}


AudioBuffer::~AudioBuffer()
{
  if (m_buffer)
    free(m_buffer);
  m_buffer = NULL;
}


int32_t AudioBuffer::getBufsize()
{
  return m_buffSize;
}


void AudioBuffer::setBufsize(size_t mbs)
{
  m_buffSizePSRAM = m_buffSizeRAM = mbs;
  if (!m_f_init)
    m_buffSize = mbs;
}


size_t AudioBuffer::init()
{
  if (m_buffer)
    free(m_buffer);
  m_buffer = NULL;
  m_f_init = false;
  m_f_psramFound = false;
  m_buffSize = 0;
  m_reservedSize = 0;
  if (psramInit() && m_buffSizePSRAM > m_resBuffSizePSRAM &&
      m_buffSizePSRAM - m_resBuffSizePSRAM > m_maxBlockSize)
  {  // PSRAM found, AudioBuffer will be allocated in PSRAM
    m_f_psramFound = true;
    m_buffSize = m_buffSizePSRAM;
    m_buffer = (uint8_t*)ps_calloc(m_buffSize, sizeof(uint8_t));
    m_buffSize = m_buffSizePSRAM - m_resBuffSizePSRAM;
  }
  if (m_buffer == NULL && m_buffSizeRAM > m_resBuffSizeRAM &&
      m_buffSizeRAM - m_resBuffSizeRAM > m_maxBlockSize)
  {  // PSRAM not found, not configured or not enough available
    m_f_psramFound = false;
    m_buffer = (uint8_t*)calloc(m_buffSizeRAM, sizeof(uint8_t));
    m_buffSize = m_buffSizeRAM - m_resBuffSizeRAM;
  }

  if (!m_buffer)
    return 0;

  m_reservedSize = m_f_psramFound ? m_resBuffSizePSRAM : m_resBuffSizeRAM;
  m_f_init = true;
  resetBuffer();
  return m_buffSize;
}


bool AudioBuffer::isInitialized()
{
  return m_f_init;
}


void AudioBuffer::changeMaxBlockSize(uint16_t mbs)
{
  m_maxBlockSize = mbs;
  return;
}


bool AudioBuffer::ensureMaxBlockSize(uint16_t mbs)
{
  if (m_reservedSize >= mbs && m_buffSize > mbs)
  {
    m_maxBlockSize = mbs;
    return true;
  }

  const size_t filled = bufferFilled();
  const size_t buffer_size = max(m_buffSize, (size_t)mbs + 1);
  uint8_t* buffer = nullptr;
  bool in_psram = false;
  if (psramInit())
  {
    buffer = (uint8_t*)ps_malloc(buffer_size + mbs);
    in_psram = buffer != nullptr;
  }
  if (!buffer)
    buffer = (uint8_t*)malloc(buffer_size + mbs);
  if (!buffer)
    return false;

  const size_t first_part = min(filled, (size_t)(m_endPtr - m_readPtr));
  memcpy(buffer, m_readPtr, first_part);
  memcpy(buffer + first_part, m_buffer, filled - first_part);
  free(m_buffer);
  m_buffer = buffer;
  m_buffSize = buffer_size;
  m_reservedSize = mbs;
  m_maxBlockSize = mbs;
  m_readPtr = m_buffer;
  m_endPtr = m_buffer + m_buffSize;
  m_writePtr = filled == m_buffSize ? m_buffer : m_buffer + filled;
  m_f_isEmpty = filled == 0;
  m_f_psramFound = in_psram;
  return true;
}


uint16_t AudioBuffer::getMaxBlockSize()
{
  return m_maxBlockSize;
}


size_t AudioBuffer::freeSpace()
{
  if (m_readPtr == m_writePtr)
    return m_f_isEmpty ? m_buffSize : 0;
  if (m_readPtr < m_writePtr)
    return (m_endPtr - m_writePtr) + (m_readPtr - m_buffer);

  return m_readPtr - m_writePtr;
}


size_t AudioBuffer::writeSpace()
{
  if (m_readPtr == m_writePtr)
    return m_f_isEmpty ? (m_endPtr - m_writePtr) : 0;
  if (m_readPtr < m_writePtr)
    return m_endPtr - m_writePtr;

  return m_readPtr - m_writePtr;
}


size_t AudioBuffer::bufferFilled()
{
  if (m_readPtr == m_writePtr)
    return m_f_isEmpty ? 0 : m_buffSize;
  if (m_readPtr < m_writePtr)
    return m_writePtr - m_readPtr;

  return (m_endPtr - m_readPtr) + (m_writePtr - m_buffer);
}


size_t AudioBuffer::getMaxAvailableBytes()
{
  if (m_readPtr == m_writePtr)
    return m_f_isEmpty ? 0 : (m_endPtr - m_readPtr);
  if (m_readPtr < m_writePtr)
    return m_writePtr - m_readPtr;

  return m_endPtr - m_readPtr;
}


void AudioBuffer::bytesWritten(size_t bw)
{
  if (!bw)
    return;
  m_writePtr += bw;
  if (m_writePtr == m_endPtr)
  {
    m_writePtr = m_buffer;
  }
  if (m_writePtr > m_endPtr)
    log_e("m_writePtr %i, m_endPtr %i", m_writePtr, m_endPtr);
  m_f_isEmpty = false;
}


void AudioBuffer::bytesWasRead(size_t br)
{
  if (!br)
    return;
  m_readPtr += br;
  if (m_readPtr >= m_endPtr)
  {
    size_t tmp = m_readPtr - m_endPtr;
    m_readPtr = m_buffer + tmp;
  }
  if (m_readPtr == m_writePtr)
    m_f_isEmpty = true;
}


uint8_t* AudioBuffer::getWritePtr()
{
  return m_writePtr;
}


uint8_t* AudioBuffer::getReadPtr()
{
  int32_t len = m_endPtr - m_readPtr;
  if (len < m_maxBlockSize)
  {                                                      // be sure the last frame is completed
    memcpy(m_endPtr, m_buffer, m_maxBlockSize - (len));  // cpy from m_buffer to m_endPtr with len
  }
  return m_readPtr;
}


void AudioBuffer::resetBuffer()
{
  m_writePtr = m_buffer;
  m_readPtr = m_buffer;
  m_endPtr = m_buffer + m_buffSize;
  m_f_isEmpty = true;
}

