#include <math.h>

#include "Audio.h"
#include "bus/I2S_Out_Bus.h"

using namespace pixeler;

static constexpr float EQUALIZER_LOW_FREQUENCY = 250.0f;
static constexpr float EQUALIZER_HIGH_FREQUENCY = 4000.0f;
static constexpr float EQUALIZER_MAX_GAIN_DB = 12.0f;
static constexpr float EQUALIZER_TWO_PI = 6.28318530717958647692f;
static constexpr float SPECTRUM_INV_256 = 1.0f / 256.0f;
static constexpr float DITHER_SCALE = 1.0f / 65536.0f;
static constexpr size_t SAMPLE_SIZE = 4;
static const float SPECTRUM_FREQUENCIES[16] = {
    65.0f, 90.0f, 125.0f, 175.0f, 245.0f, 345.0f, 485.0f, 680.0f,
    955.0f, 1340.0f, 1880.0f, 2640.0f, 3900.0f, 5200.0f, 7000.0f, 9500.0f};

void Audio::playChunk()
{
  if (playchunk_count == 0)
  {
    float equalizer_gains[3];
    bool equalizer_enabled;
    uint32_t equalizer_generation;
    portENTER_CRITICAL(&_equalizer_lock);
    equalizer_enabled = _equalizer_enabled;
    equalizer_generation = _equalizer_generation;
    memcpy(equalizer_gains, _equalizer_gains, sizeof(equalizer_gains));
    portEXIT_CRITICAL(&_equalizer_lock);

    if (equalizer_enabled)
    {
      if (!_equalizer_applied_enabled || _equalizer_sample_rate != m_sampleRate ||
          _equalizer_applied_generation != equalizer_generation)
      {
        for (int i = 0; i < 3; i++)
        {
          memset(_equalizer_filters[i].z1, 0, sizeof(_equalizer_filters[i].z1));
          memset(_equalizer_filters[i].z2, 0, sizeof(_equalizer_filters[i].z2));
        }
        _equalizer_sample_rate = m_sampleRate;
        _equalizer_applied_generation = equalizer_generation;
        updateEqualizer(equalizer_gains[0], equalizer_gains[1], equalizer_gains[2]);
      }
      else if (equalizer_gains[0] != _equalizer_applied_gains[0] ||
               equalizer_gains[1] != _equalizer_applied_gains[1] ||
               equalizer_gains[2] != _equalizer_applied_gains[2])
        updateEqualizer(equalizer_gains[0], equalizer_gains[1], equalizer_gains[2]);
    }
    _equalizer_applied_enabled = equalizer_enabled;

    if (getChannels() == 1)
    {
      for (int i = m_validSamples - 1; i >= 0; --i)
      {
        int16_t sample = m_outBuff[i];
        m_outBuff[2 * i] = sample;
        m_outBuff[2 * i + 1] = sample;
      }
    }

    const size_t frame_count = static_cast<size_t>(m_validSamples);
    if (m_f_forceMono && m_channels == 2)
    {
      int16_t* sample = m_outBuff;
      for (size_t i = 0; i < frame_count; ++i, sample += 2)
      {
        const int16_t mono = static_cast<int16_t>((static_cast<int32_t>(sample[LEFTCHANNEL]) + sample[RIGHTCHANNEL]) >> 1);
        sample[LEFTCHANNEL] = mono;
        sample[RIGHTCHANNEL] = mono;
      }
    }

    if (equalizer_enabled)
    {
      const EqualizerFilter f0 = _equalizer_filters[0];
      const EqualizerFilter f1 = _equalizer_filters[1];
      const EqualizerFilter f2 = _equalizer_filters[2];
      float z1_0_l = f0.z1[0], z2_0_l = f0.z2[0], z1_0_r = f0.z1[1], z2_0_r = f0.z2[1];
      float z1_1_l = f1.z1[0], z2_1_l = f1.z2[0], z1_1_r = f1.z1[1], z2_1_r = f1.z2[1];
      float z1_2_l = f2.z1[0], z2_2_l = f2.z2[0], z1_2_r = f2.z1[1], z2_2_r = f2.z2[1];

      int16_t* sample = m_outBuff;
      for (size_t i = 0; i < frame_count; ++i, sample += 2)
      {
        float vl = static_cast<float>(sample[0]);
        float out = f0.b0 * vl + z1_0_l;
        z1_0_l = f0.b1 * vl - f0.a1 * out + z2_0_l;
        z2_0_l = f0.b2 * vl - f0.a2 * out;
        vl = out;

        out = f1.b0 * vl + z1_1_l;
        z1_1_l = f1.b1 * vl - f1.a1 * out + z2_1_l;
        z2_1_l = f1.b2 * vl - f1.a2 * out;
        vl = out;

        out = f2.b0 * vl + z1_2_l;
        z1_2_l = f2.b1 * vl - f2.a1 * out + z2_2_l;
        z2_2_l = f2.b2 * vl - f2.a2 * out;
        if (out > 32767.0f)
          out = 32767.0f;
        else if (out < -32768.0f)
          out = -32768.0f;
        sample[0] = static_cast<int16_t>(out);

        float vr = static_cast<float>(sample[1]);
        out = f0.b0 * vr + z1_0_r;
        z1_0_r = f0.b1 * vr - f0.a1 * out + z2_0_r;
        z2_0_r = f0.b2 * vr - f0.a2 * out;
        vr = out;

        out = f1.b0 * vr + z1_1_r;
        z1_1_r = f1.b1 * vr - f1.a1 * out + z2_1_r;
        z2_1_r = f1.b2 * vr - f1.a2 * out;
        vr = out;

        out = f2.b0 * vr + z1_2_r;
        z1_2_r = f2.b1 * vr - f2.a1 * out + z2_2_r;
        z2_2_r = f2.b2 * vr - f2.a2 * out;
        if (out > 32767.0f)
          out = 32767.0f;
        else if (out < -32768.0f)
          out = -32768.0f;
        sample[1] = static_cast<int16_t>(out);
      }

      _equalizer_filters[0].z1[0] = z1_0_l;
      _equalizer_filters[0].z2[0] = z2_0_l;
      _equalizer_filters[0].z1[1] = z1_0_r;
      _equalizer_filters[0].z2[1] = z2_0_r;
      _equalizer_filters[1].z1[0] = z1_1_l;
      _equalizer_filters[1].z2[0] = z2_1_l;
      _equalizer_filters[1].z1[1] = z1_1_r;
      _equalizer_filters[1].z2[1] = z2_1_r;
      _equalizer_filters[2].z1[0] = z1_2_l;
      _equalizer_filters[2].z2[0] = z2_2_l;
      _equalizer_filters[2].z1[1] = z1_2_r;
      _equalizer_filters[2].z2[1] = z2_2_r;
    }

    if (_spectrum_enabled.load(std::memory_order_relaxed))
      collectSpectrum(m_outBuff, frame_count);

    if (m_limit_left != 1.0f || m_limit_right != 1.0f)
    {
      const float limit_left = m_limit_left;
      const float limit_right = m_limit_right;
      if (limit_left == 0.0f && limit_right == 0.0f)
      {
        memset(m_outBuff, 0, frame_count * 2u * sizeof(int16_t));
      }
      else
      {
        uint32_t rng = _dither_state;
        int16_t* sample = m_outBuff;
        for (size_t i = 0; i < frame_count; ++i, sample += 2)
        {
          if (limit_left != 0.0f)
          {
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            const float dither = static_cast<float>(static_cast<int32_t>(rng & 0xFFFFu) - static_cast<int32_t>(rng >> 16)) * DITHER_SCALE;
            int32_t out = lrintf(sample[LEFTCHANNEL] * limit_left + dither);
            if (out > 32767)
              out = 32767;
            else if (out < -32768)
              out = -32768;
            sample[LEFTCHANNEL] = static_cast<int16_t>(out);
          }
          else
          {
            sample[LEFTCHANNEL] = 0;
          }

          if (limit_right != 0.0f)
          {
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            const float dither = static_cast<float>(static_cast<int32_t>(rng & 0xFFFFu) - static_cast<int32_t>(rng >> 16)) * DITHER_SCALE;
            int32_t out = lrintf(sample[RIGHTCHANNEL] * limit_right + dither);
            if (out > 32767)
              out = 32767;
            else if (out < -32768)
              out = -32768;
            sample[RIGHTCHANNEL] = static_cast<int16_t>(out);
          }
          else
          {
            sample[RIGHTCHANNEL] = 0;
          }
        }
        _dither_state = rng;
      }
    }
  }

  size_t i2s_bytesConsumed = _i2s_out.write(m_outBuff + playchunk_count, m_validSamples * 2);
  if (i2s_bytesConsumed == 0)
    return;

  m_validSamples -= i2s_bytesConsumed / SAMPLE_SIZE;
  playchunk_count += i2s_bytesConsumed / 2;

  if (m_validSamples <= 0)
  {
    m_validSamples = 0;
    playchunk_count = 0;
  }
}

void Audio::setSpectrumEnabled(bool enabled)
{
  if (_spectrum_enabled.load(std::memory_order_relaxed) != enabled)
  {
    _spectrum_generation.fetch_add(1, std::memory_order_relaxed);
    _spectrum_enabled.store(enabled, std::memory_order_release);
  }
}

void Audio::collectSpectrum(const int16_t* samples, size_t frame_count)
{
  const uint32_t generation = _spectrum_generation.load(std::memory_order_relaxed);
  if (_spectrum_sample_rate != m_sampleRate || _spectrum_applied_generation != generation)
  {
    _spectrum_sample_rate = m_sampleRate;
    _spectrum_applied_generation = generation;
    uint32_t divisor = (m_sampleRate + 11025) / 22050;
    if (divisor < 1)
      divisor = 1;
    else if (divisor > 255)
      divisor = 255;
    _spectrum_divisor = divisor;
    _spectrum_effective_rate.store(m_sampleRate / divisor, std::memory_order_relaxed);
    _spectrum_sum = 0;
    _spectrum_accumulated = 0;
    _spectrum_written.store(0, std::memory_order_release);
    _spectrum_ready_generation.store(generation, std::memory_order_release);
  }

  uint32_t written = _spectrum_written.load(std::memory_order_relaxed);
  const uint32_t start_written = written;
  const uint8_t divisor = _spectrum_divisor;

  if (divisor == 1)
  {
    for (size_t i = 0; i < frame_count; ++i, samples += 2)
    {
      const int32_t mono = (static_cast<int32_t>(samples[0]) + samples[1]) >> 1;
      _spectrum_samples[written & 1023u].store(mono, std::memory_order_relaxed);
      ++written;
    }
  }
  else
  {
    int32_t sum = _spectrum_sum;
    uint8_t accumulated = _spectrum_accumulated;
    for (size_t i = 0; i < frame_count; ++i, samples += 2)
    {
      sum += (static_cast<int32_t>(samples[0]) + samples[1]) >> 1;
      if (++accumulated < divisor)
        continue;

      _spectrum_samples[written & 1023u].store(sum / divisor, std::memory_order_relaxed);
      ++written;
      sum = 0;
      accumulated = 0;
    }
    _spectrum_sum = sum;
    _spectrum_accumulated = accumulated;
  }

  if (written != start_written)
    _spectrum_written.store(written, std::memory_order_release);
}

bool Audio::getSpectrum(uint8_t* bands, float gain, float high_gain, float low_gain, float mid_gain)
{
  memset(bands, 0, 16);
  if (!_spectrum_enabled.load(std::memory_order_acquire))
    return false;

  const uint32_t generation = _spectrum_generation.load(std::memory_order_relaxed);
  if (_spectrum_ready_generation.load(std::memory_order_acquire) != generation)
    return false;
  const uint32_t written = _spectrum_written.load(std::memory_order_acquire);
  if (written < 1024)
    return false;

  const uint32_t sample_rate = _spectrum_effective_rate.load(std::memory_order_relaxed);
  if (sample_rate != _spectrum_analysis_rate)
  {
    for (uint8_t band = 0; band < 16; ++band)
    {
      const float band_sample_rate = band < 10 ? sample_rate * 0.5f : static_cast<float>(sample_rate);
      _spectrum_coefficients[band] = 2.0f * cosf(EQUALIZER_TWO_PI * SPECTRUM_FREQUENCIES[band] / band_sample_rate);
    }
    _spectrum_analysis_rate = sample_rate;
  }
  float samples[512];
  for (uint32_t i = 0; i < 512; ++i)
  {
    const float window = (i < 256 ? i : 511 - i) * SPECTRUM_INV_256;
    const int32_t first = _spectrum_samples[(written + 2 * i) & 1023u].load(std::memory_order_relaxed);
    const int32_t second = _spectrum_samples[(written + 2 * i + 1) & 1023u].load(std::memory_order_relaxed);
    samples[i] = (first + second) * 0.5f * window;
  }
  if (_spectrum_generation.load(std::memory_order_relaxed) != generation ||
      _spectrum_ready_generation.load(std::memory_order_acquire) != generation)
    return false;

  gain = fmaxf(0.0f, fminf(1.0f, gain));
  high_gain = fmaxf(1.0f, fminf(10.0f, high_gain));
  low_gain = fmaxf(1.0f, fminf(10.0f, low_gain));
  mid_gain = fmaxf(1.0f, fminf(10.0f, mid_gain));
  for (uint8_t band = 0; band < 16; band += 2)
  {
    if (band == 10)
    {
      for (uint32_t i = 0; i < 512; ++i)
      {
        const float window = (i < 256 ? i : 511 - i) * SPECTRUM_INV_256;
        samples[i] = _spectrum_samples[(written + 512 + i) & 1023u].load(std::memory_order_relaxed) * window;
      }
      if (_spectrum_generation.load(std::memory_order_relaxed) != generation ||
          _spectrum_ready_generation.load(std::memory_order_acquire) != generation)
      {
        memset(bands, 0, 16);
        return false;
      }
    }
    const float band_sample_rate = band < 10 ? sample_rate * 0.5f : sample_rate;
    if (SPECTRUM_FREQUENCIES[band] >= band_sample_rate * 0.5f)
      continue;
    const float coefficient = _spectrum_coefficients[band];
    const float next_coefficient = _spectrum_coefficients[band + 1];
    float previous = 0.0f, previous2 = 0.0f;
    float next_previous = 0.0f, next_previous2 = 0.0f;
    for (uint16_t i = 0; i < 512; ++i)
    {
      const float current = samples[i] + coefficient * previous - previous2;
      const float next_current = samples[i] + next_coefficient * next_previous - next_previous2;
      previous2 = previous;
      previous = current;
      next_previous2 = next_previous;
      next_previous = next_current;
    }
    const float powers[] = {
        previous * previous + previous2 * previous2 - coefficient * previous * previous2,
        next_previous * next_previous + next_previous2 * next_previous2 - next_coefficient * next_previous * next_previous2};
    for (uint8_t i = 0; i < 2; ++i)
    {
      const uint8_t current_band = band + i;
      if (SPECTRUM_FREQUENCIES[current_band] >= band_sample_rate * 0.5f)
        continue;
      const float low_mix = current_band < 4 ? 1.0f : current_band < 8 ? (8 - current_band) / 4.0f :
                                                                         0.0f;
      const float high_mix = current_band > 10 ? (current_band - 10) / 5.0f : 0.0f;
      const float band_gain = gain * (low_gain * low_mix + high_gain * high_mix + mid_gain * (1.0f - low_mix - high_mix));
      const float level = sqrtf(fmaxf(powers[i], 0.0f)) * (255.0f * 5.0f / (32768.0f * 128.0f)) * band_gain;
      bands[current_band] = static_cast<uint8_t>(fminf(level, 255.0f));
    }
  }
  return true;
}

void Audio::forceMono(bool m)
{                     // #100 mono option
  m_f_forceMono = m;  // false stereo, true mono
}

void Audio::setEqualizerEnabled(bool enabled)
{
  portENTER_CRITICAL(&_equalizer_lock);
  _equalizer_enabled = enabled;
  portEXIT_CRITICAL(&_equalizer_lock);
}

bool Audio::setEqualizer(float low_db, float mid_db, float high_db)
{
  if (!isfinite(low_db) || !isfinite(mid_db) || !isfinite(high_db) ||
      fabsf(low_db) > EQUALIZER_MAX_GAIN_DB || fabsf(mid_db) > EQUALIZER_MAX_GAIN_DB ||
      fabsf(high_db) > EQUALIZER_MAX_GAIN_DB)
    return false;

  portENTER_CRITICAL(&_equalizer_lock);
  _equalizer_gains[0] = low_db;
  _equalizer_gains[1] = mid_db;
  _equalizer_gains[2] = high_db;
  portEXIT_CRITICAL(&_equalizer_lock);
  return true;
}

void Audio::updateEqualizer(float low_db, float mid_db, float high_db)
{
  const float high_frequency = min(EQUALIZER_HIGH_FREQUENCY, _equalizer_sample_rate * 0.45f);
  const float low_frequency = min(EQUALIZER_LOW_FREQUENCY, high_frequency * 0.5f);
  const float frequencies[3] = {low_frequency, sqrtf(low_frequency * high_frequency), high_frequency};
  const float gains[3] = {low_db, mid_db, high_db};
  const float ratio = high_frequency / low_frequency;
  const float mid_q = sqrtf(ratio) / (ratio - 1.0f);

  for (int band = 0; band < 3; band++)
  {
    const float amplitude = powf(10.0f, gains[band] / 40.0f);
    const float omega = EQUALIZER_TWO_PI * frequencies[band] / _equalizer_sample_rate;
    const float cosine = cosf(omega);
    const float sine = sinf(omega);
    float b0, b1, b2, a0, a1, a2;

    if (band == 1)
    {
      const float alpha = sine / (2.0f * mid_q);
      b0 = 1.0f + alpha * amplitude;
      b1 = -2.0f * cosine;
      b2 = 1.0f - alpha * amplitude;
      a0 = 1.0f + alpha / amplitude;
      a1 = b1;
      a2 = 1.0f - alpha / amplitude;
    }
    else
    {
      const float beta = sqrtf(2.0f * amplitude) * sine;
      const float plus = amplitude + 1.0f;
      const float minus = amplitude - 1.0f;
      if (band == 0)
      {
        b0 = amplitude * (plus - minus * cosine + beta);
        b1 = 2.0f * amplitude * (minus - plus * cosine);
        b2 = amplitude * (plus - minus * cosine - beta);
        a0 = plus + minus * cosine + beta;
        a1 = -2.0f * (minus + plus * cosine);
        a2 = plus + minus * cosine - beta;
      }
      else
      {
        b0 = amplitude * (plus + minus * cosine + beta);
        b1 = -2.0f * amplitude * (minus + plus * cosine);
        b2 = amplitude * (plus + minus * cosine - beta);
        a0 = plus - minus * cosine + beta;
        a1 = 2.0f * (minus - plus * cosine);
        a2 = plus - minus * cosine - beta;
      }
    }

    EqualizerFilter& filter = _equalizer_filters[band];
    filter.b0 = b0 / a0;
    filter.b1 = b1 / a0;
    filter.b2 = b2 / a0;
    filter.a1 = a1 / a0;
    filter.a2 = a2 / a0;
    _equalizer_applied_gains[band] = gains[band];
  }
}

void Audio::setBalance(int8_t bal)
{  // bal -16...16
  if (bal < -16)
    bal = -16;
  if (bal > 16)
    bal = 16;
  m_balance = bal;

  computeLimit();
}

void Audio::setVolumeSteps(uint8_t steps)
{
  m_vol_steps = steps;
  if (steps < 1)
    m_vol_steps = 64; /* avoid div-by-zero :-) */
}

uint8_t Audio::maxVolume()
{
  return m_vol_steps;
}

void Audio::setVolume(uint8_t vol, uint8_t curve)
{  // curve 0: default, curve 1: flat at the beginning

  if (vol > m_vol_steps)
    m_vol = m_vol_steps;
  else
    m_vol = vol;

  if (curve > 1)
    m_curve = 1;
  else
    m_curve = curve;

  computeLimit();
}

uint8_t Audio::getVolume()
{
  return m_vol;
}

void Audio::computeLimit()
{  // is calculated when the volume or balance changes
  float l = 1.0f, r = 1.0f, v = 1.0f;

  /* balance is left -16...+16 right */
  /* logarithmic scaling of balance, too? */
  if (m_balance > 0)
  {
    r -= static_cast<float>(m_balance) / 16.0f;
  }
  else if (m_balance < 0)
  {
    l -= static_cast<float>(abs(m_balance)) / 16.0f;
  }

  switch (m_curve)
  {
    case 0:
      v = static_cast<float>(m_vol * m_vol) / static_cast<float>(m_vol_steps * m_vol_steps);  // square (default)
      break;
    case 1:  // logarithmic
      if (m_vol > 0 && m_vol_steps == 1)
      {
        v = 1.0f;
      }
      else if (m_vol > 0)
      {
        v = m_vol * (expf((m_vol - 1) * logf(m_vol_steps) / (m_vol_steps - 1)) / m_vol_steps) / m_vol_steps;
      }
      else
      {
        v = 0;
      }
      break;
  }

  m_limit_left = l * v;
  m_limit_right = r * v;
}
