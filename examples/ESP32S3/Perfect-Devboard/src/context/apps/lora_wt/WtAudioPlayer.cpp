#include "WtAudioPlayer.h"

#include <Arduino.h>

#include "bus/I2S_Out_Bus.h"

static constexpr uint32_t OUT_SAMPLE_RATE_16K{16000u};
static constexpr float OUT_LPF_CUTOFF_HZ{3400.0f};
// TODO: DMA-буфер I2S_Out_Bus має обсяг ~510 мс і вже налаштований із auto_clear = true.
// Виклик clearBuffer() у tick() робить disable()/enable(), що може спричиняти клацання на ЦАП
// або обрізати кінцівку фрази, якщо таймаут виявиться меншим за накопичений у DMA звук.
static constexpr uint32_t SILENCE_TIMEOUT_MS{650u};

using namespace pixeler;
using namespace lora_wt;

WtAudioPlayer::~WtAudioPlayer()
{
  end();
}

bool WtAudioPlayer::begin(const WtDecoderSettings& settings)
{
  if (_i2s_inited)
    return true;

  _settings = settings;
  _out_lpf.init(OUT_LPF_CUTOFF_HZ, OUT_SAMPLE_RATE_16K);
  _prev_sample = 0;
  _audio_active = false;

  if (!_i2s_out.init(OUT_SAMPLE_RATE_16K))
  {
    log_e("Не вдалося ініціалізувати I2S Out для рації");
    return false;
  }

  _i2s_out.clearBuffer();
  if (_i2s_out.enable() != ESP_OK)
  {
    log_e("Не вдалося увімкнути I2S Out для рації");
    _i2s_out.deinit();
    return false;
  }

  _i2s_inited = true;
  return true;
}

void WtAudioPlayer::end()
{
  destroyCodec();

  if (_i2s_inited)
  {
    _i2s_out.clearBuffer();
    _i2s_out.disable();
    _i2s_out.deinit();
    _i2s_inited = false;
  }

  _audio_active = false;
  _prev_sample = 0;
}

void WtAudioPlayer::applySettings(const WtDecoderSettings& settings)
{
  _settings = settings;
  applyCodecPostFilter();
}

void WtAudioPlayer::decodeAndPlay(CodecMode mode, const uint8_t* frames_data, uint8_t data_len)
{
  if (!_i2s_inited || !frames_data || data_len == 0u)
    return;

  if (!ensureCodec(mode))
    return;

  const uint8_t frame_bytes = getCodecFrameBytes(mode);
  if (frame_bytes == 0u || _samples_per_frame == 0u || _samples_per_frame > MAX_SAMPLES_8K)
    return;

  const uint8_t frame_count = static_cast<uint8_t>(data_len / frame_bytes);
  const size_t samples_16k = static_cast<size_t>(_samples_per_frame) * 2u;

  for (uint8_t i{0u}; i < frame_count; ++i)
  {
    const uint8_t* frame_ptr = frames_data + static_cast<size_t>(i) * frame_bytes;
    codec2_decode(_codec2, _pcm_8k, frame_ptr);

    if (_settings.volume_db != 0)
      volume(_pcm_8k, _samples_per_frame, _settings.volume_db);

    upsampleX2Linear(_pcm_8k, _pcm_16k, _samples_per_frame, _prev_sample);

    if (_settings.output_lpf)
      _out_lpf.filter(_pcm_16k, samples_16k);

    _i2s_out.write(_pcm_16k, samples_16k, true);
  }

  _last_play_ms = millis();
  _audio_active = true;
}

void WtAudioPlayer::tick()
{
  if (!_i2s_inited || !_audio_active)
    return;

  if (millis() - _last_play_ms >= SILENCE_TIMEOUT_MS)
  {
    _i2s_out.clearBuffer();
    _prev_sample = 0;
    _audio_active = false;
  }
}

bool WtAudioPlayer::isInited() const
{
  return _i2s_inited;
}

bool WtAudioPlayer::ensureCodec(CodecMode mode)
{
  if (_codec2 && _codec_mode == mode)
    return true;

  destroyCodec();
  _codec2 = codec2_create(toLibCodec2Mode(mode));
  if (!_codec2)
  {
    log_e("Не вдалося створити декодер Codec2 (режим %u)", static_cast<unsigned>(mode));
    return false;
  }

  _codec_mode = mode;
  _samples_per_frame = static_cast<uint16_t>(codec2_samples_per_frame(_codec2));
  applyCodecPostFilter();
  return true;
}

void WtAudioPlayer::applyCodecPostFilter()
{
  if (!_codec2)
    return;

  if (_codec_mode == CODEC_700C)
  {
    codec2_700c_post_filter(_codec2, _settings.lpc_post_filter);
    codec2_700c_eq(_codec2, _settings.bass_boost);
    return;
  }

  codec2_set_lpc_post_filter(_codec2,
                             _settings.lpc_post_filter ? 1 : 0,
                             _settings.bass_boost ? 1 : 0,
                             _settings.lpc_beta,
                             _settings.lpc_gamma);
}

void WtAudioPlayer::destroyCodec()
{
  if (_codec2)
  {
    codec2_destroy(_codec2);
    _codec2 = nullptr;
  }
}
