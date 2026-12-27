#include "AmrDecoder.h"
#include "interf_dec.h"

namespace pixeler
{
  static constexpr uint8_t FRAME_BYTES[] = {13, 14, 16, 18, 20, 21, 27, 32, 6, 0, 0, 0, 0, 0, 0, 1};

  AmrDecoder::~AmrDecoder()
  {
    if (_state)
      Decoder_Interface_exit(_state);
  }

  bool AmrDecoder::init()
  {
    if (_state)
      Decoder_Interface_exit(_state);

    _state = Decoder_Interface_init();
    return _state != nullptr;
  }

  uint32_t AmrDecoder::decode(const uint8_t* data, uint32_t size, int16_t* samples)
  {
    if (!_state || !size || (data[0] & 0x83))
      return 0;

    const uint32_t length = FRAME_BYTES[(data[0] >> 3) & 15];
    if (!length || length > size)
      return 0;

    Decoder_Interface_Decode(_state, data, samples, !(data[0] & 4));
    return length;
  }
}
