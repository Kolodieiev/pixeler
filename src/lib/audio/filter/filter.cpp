#include "filter.h"

static constexpr float MIN_AGC_GAIN{0.01f};
static constexpr float MIN_AGC_DB{-15.0f};
static constexpr float MAX_AGC_DB{0.0f};
static constexpr float FULL_SCALE_SQ_F{32768.0f * 32768.0f};

static constexpr float TWO_PI_F{6.2831853f};
static constexpr float BUTTERWORTH_Q{0.70710678f};
static constexpr float SAMPLE_MAX_F{32767.0f};
static constexpr float SAMPLE_MIN_F{-32768.0f};

void downsampleX2(const int16_t* in_buff, int16_t* out_buff, size_t in_size)
{
  const int16_t* in_end = in_buff + (in_size & ~size_t{1u});

  while (in_buff < in_end)
  {
    *out_buff++ = static_cast<int16_t>((static_cast<int32_t>(in_buff[0]) + static_cast<int32_t>(in_buff[1])) >> 1);
    in_buff += 2;
  }
}

void upsampleX2(const int16_t* in_buff, int16_t* out_buff, size_t in_size)
{
  const int16_t* in_end = in_buff + in_size;

  while (in_buff < in_end)
  {
    const int16_t sample = *in_buff++;
    *out_buff++ = sample;
    *out_buff++ = sample;
  }
}

void upsampleX2Linear(const int16_t* in_buff, int16_t* out_buff, size_t in_size, int16_t& prev_sample)
{
  int32_t prev = prev_sample;

  for (size_t i = 0; i < in_size; ++i)
  {
    const int32_t curr = in_buff[i];
    *out_buff++ = static_cast<int16_t>((prev + curr) >> 1);
    *out_buff++ = static_cast<int16_t>(curr);
    prev = curr;
  }

  prev_sample = static_cast<int16_t>(prev);
}

void volume(int16_t* in_buff, size_t in_size, int16_t gain_db)
{
  if (gain_db == 0 || in_size == 0u)
    return;

  const float gain = powf(10.0f, static_cast<float>(gain_db) * 0.05f);

  for (size_t i = 0; i < in_size; ++i)
  {
    const float x = static_cast<float>(in_buff[i]) * gain;

    if (x > SAMPLE_MAX_F)
      in_buff[i] = INT16_MAX;
    else if (x < SAMPLE_MIN_F)
      in_buff[i] = INT16_MIN;
    else
      in_buff[i] = static_cast<int16_t>(x);
  }
}

HighPassFilter::HighPassFilter()
{
  init();
}

void HighPassFilter::init(float cutoff_freq, uint32_t sample_rate)
{
  if (sample_rate == 0u || cutoff_freq <= 0.0f || cutoff_freq >= static_cast<float>(sample_rate) * 0.5f)
  {
    log_e("Некоректні параметри HighPassFilter: cutoff=%.2f, sample_rate=%lu", cutoff_freq, static_cast<unsigned long>(sample_rate));
    return;
  }

  const float omega = TWO_PI_F * cutoff_freq / static_cast<float>(sample_rate);
  const float cos_omega = cosf(omega);
  const float sin_omega = sinf(omega);
  const float alpha = sin_omega / (2.0f * BUTTERWORTH_Q);

  const float inv_a0 = 1.0f / (1.0f + alpha);
  const float b0 = (1.0f + cos_omega) * 0.5f;

  a0 = b0 * inv_a0;
  a1 = -(1.0f + cos_omega) * inv_a0;
  a2 = a0;
  b1 = (-2.0f * cos_omega) * inv_a0;
  b2 = (1.0f - alpha) * inv_a0;

  x1 = x2 = y1 = y2 = 0.0f;
}

void HighPassFilter::filter(int16_t* buffer, size_t buffer_size)
{
  float lx1 = x1;
  float lx2 = x2;
  float ly1 = y1;
  float ly2 = y2;

  const float la0 = a0;
  const float la1 = a1;
  const float la2 = a2;
  const float lb1 = b1;
  const float lb2 = b2;

  for (size_t i = 0; i < buffer_size; ++i)
  {
    const float x0 = static_cast<float>(buffer[i]);
    const float y0 = la0 * x0 + la1 * lx1 + la2 * lx2 - lb1 * ly1 - lb2 * ly2;

    if (y0 > SAMPLE_MAX_F)
      buffer[i] = INT16_MAX;
    else if (y0 < SAMPLE_MIN_F)
      buffer[i] = INT16_MIN;
    else
      buffer[i] = static_cast<int16_t>(y0);

    lx2 = lx1;
    lx1 = x0;
    ly2 = ly1;
    ly1 = y0;
  }

  x1 = lx1;
  x2 = lx2;
  y1 = ly1;
  y2 = ly2;
}

LowPassFilter::LowPassFilter()
{
  init();
}

void LowPassFilter::init(float cutoff_freq, uint32_t sample_rate)
{
  if (sample_rate == 0u || cutoff_freq <= 0.0f || cutoff_freq >= static_cast<float>(sample_rate) * 0.5f)
  {
    log_e("Некоректні параметри LowPassFilter: cutoff=%.2f, sample_rate=%lu", cutoff_freq, static_cast<unsigned long>(sample_rate));
    return;
  }

  const float omega = TWO_PI_F * cutoff_freq / static_cast<float>(sample_rate);
  const float cos_omega = cosf(omega);
  const float sin_omega = sinf(omega);
  const float alpha = sin_omega / (2.0f * BUTTERWORTH_Q);

  const float inv_a0 = 1.0f / (1.0f + alpha);
  const float b0 = (1.0f - cos_omega) * 0.5f;

  a0 = b0 * inv_a0;
  a1 = (1.0f - cos_omega) * inv_a0;
  a2 = a0;
  b1 = (-2.0f * cos_omega) * inv_a0;
  b2 = (1.0f - alpha) * inv_a0;

  x1 = x2 = y1 = y2 = 0.0f;
}

void LowPassFilter::filter(int16_t* buffer, size_t buffer_size)
{
  float lx1 = x1;
  float lx2 = x2;
  float ly1 = y1;
  float ly2 = y2;

  const float la0 = a0;
  const float la1 = a1;
  const float la2 = a2;
  const float lb1 = b1;
  const float lb2 = b2;

  for (size_t i = 0; i < buffer_size; ++i)
  {
    const float x0 = static_cast<float>(buffer[i]);
    const float y0 = la0 * x0 + la1 * lx1 + la2 * lx2 - lb1 * ly1 - lb2 * ly2;

    if (y0 > SAMPLE_MAX_F)
      buffer[i] = INT16_MAX;
    else if (y0 < SAMPLE_MIN_F)
      buffer[i] = INT16_MIN;
    else
      buffer[i] = static_cast<int16_t>(y0);

    lx2 = lx1;
    lx1 = x0;
    ly2 = ly1;
    ly1 = y0;
  }

  x1 = lx1;
  x2 = lx2;
  y1 = ly1;
  y2 = ly2;
}

void SimpleAGC::process(int16_t* buffer, size_t size)
{
  if (size == 0u)
    return;

  float sum_sq = 0.0f;
  for (size_t i = 0; i < size; ++i)
  {
    const float sample = static_cast<float>(buffer[i]);
    sum_sq += sample * sample;
  }

  const float mean_sq = sum_sq / static_cast<float>(size);

  if (mean_sq * _gain * _gain > _target_mean_sq)
    _gain *= (1.0f - _attack);
  else
    _gain *= (1.0f + _release);

  if (_gain >= 1.0f)
  {
    _gain = 1.0f;
    return;
  }

  if (_gain < MIN_AGC_GAIN)
    _gain = MIN_AGC_GAIN;

  const int32_t gain_q15 = static_cast<int32_t>(_gain * 32768.0f);
  for (size_t i = 0; i < size; ++i)
    buffer[i] = static_cast<int16_t>((static_cast<int32_t>(buffer[i]) * gain_q15) >> 15);
}

void SimpleAGC::setTargetDB(float target_dB)
{
  if (target_dB < MIN_AGC_DB)
    target_dB = MIN_AGC_DB;
  else if (target_dB > MAX_AGC_DB)
    target_dB = MAX_AGC_DB;

  _target_mean_sq = FULL_SCALE_SQ_F * powf(10.0f, target_dB * 0.1f);
}
