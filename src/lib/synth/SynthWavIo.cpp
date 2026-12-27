#include "SynthInternal.h"
#include "lib/audio/decoder/wav/WavDecoder.h"
#include "manager/FileManager.h"

static constexpr uint32_t MIN_SAMPLE_RATE{8000u};
static constexpr uint32_t MAX_WAV_SAMPLE_RATE{192000u};
static constexpr uint32_t IO_CHUNK_FRAMES{512u};
static constexpr uint32_t MAX_SEEK_POS{0x7FFFFFFFu};
static constexpr float MAX_WAV_LOAD_GAIN{2.0f};

static constexpr uint16_t WAV_FMT_PCM{1u};
static constexpr uint16_t WAV_FMT_IEEE_FLOAT{3u};
static constexpr uint16_t WAV_FMT_EXTENSIBLE{0xFFFEu};
static constexpr char WAV_RIFF_ID[]{"RIFF"};
static constexpr char WAV_WAVE_ID[]{"WAVE"};
static constexpr char WAV_FMT_ID[]{"fmt "};
static constexpr char WAV_DATA_ID[]{"data"};
static constexpr char FILE_READ_BINARY[]{"rb"};
static constexpr char FILE_WRITE_BINARY[]{"wb"};
static constexpr char WAV_SAVE_RECORDING_ERROR[]{"зупиніть запис перед збереженням WAV"};
static constexpr char WAV_SAVE_EMPTY_ERROR[]{"немає записаної доріжки для збереження"};

namespace
{
#pragma pack(push, 1)
  struct WavRiffHeader
  {
    char riff_id[4];
    uint32_t riff_size;
    char wave_id[4];
  };

  struct WavChunkHeader
  {
    char id[4];
    uint32_t size;
  };

  struct WavFmtBody
  {
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
  };

  struct WavFileHeader
  {
    char riff_id[4];
    uint32_t riff_size;
    char wave_id[4];
    char fmt_id[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data_id[4];
    uint32_t data_size;
  };
#pragma pack(pop)

  inline float decodeWavSample(const uint8_t* ptr, uint16_t audio_format, uint16_t bits_per_sample)
  {
    return pixeler::WavDecoder::sample(ptr, audio_format, bits_per_sample);
  }

  inline void decodeWavFrame(const uint8_t* ptr, const WavFmtBody& fmt, float& out_l, float& out_r)
  {
    out_l = decodeWavSample(ptr, fmt.audio_format, fmt.bits_per_sample);
    if (fmt.num_channels == 1u)
      out_r = out_l;
    else
      out_r = decodeWavSample(ptr + (fmt.bits_per_sample / 8u), fmt.audio_format, fmt.bits_per_sample);
  }
}  // namespace

namespace pixeler
{
  void SynthGenerator::__endLoopIo(SemaphoreHandle_t io_mutex)
  {
    xSemaphoreGive(io_mutex);
    portENTER_CRITICAL(&_state_mux);
    --_active_io_count;
    portEXIT_CRITICAL(&_state_mux);
  }

  void SynthGenerator::__commitWavChunk(const float* stereo_chunk, uint32_t dst_frame, uint32_t count, bool overlay, uint32_t existing_len)
  {
    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);

    for (uint32_t i{0u}; i < count; ++i)
    {
      const uint32_t frame_idx = dst_frame + i;
      const uint32_t off = frame_idx * 2u;
      const float in_l = stereo_chunk[i * 2u];
      const float in_r = stereo_chunk[i * 2u + 1u];

      if (overlay && frame_idx < existing_len)
      {
        const float old_l = static_cast<float>(dsp.loop_buf[off]) * SYNTH_INV_LOOP_HEADROOM_SCALE;
        const float old_r = static_cast<float>(dsp.loop_buf[off + 1u]) * SYNTH_INV_LOOP_HEADROOM_SCALE;
        dsp.loop_buf[off] = static_cast<int16_t>(synthSoftClipHeadroom(old_l + in_l) * SYNTH_LOOP_HEADROOM_SCALE);
        dsp.loop_buf[off + 1u] = static_cast<int16_t>(synthSoftClipHeadroom(old_r + in_r) * SYNTH_LOOP_HEADROOM_SCALE);
      }
      else
      {
        dsp.loop_buf[off] = static_cast<int16_t>(synthSoftClipHeadroom(in_l) * SYNTH_LOOP_HEADROOM_SCALE);
        dsp.loop_buf[off + 1u] = static_cast<int16_t>(synthSoftClipHeadroom(in_r) * SYNTH_LOOP_HEADROOM_SCALE);
      }
    }

    xSemaphoreGive(_loop_mutex);
  }

  bool SynthGenerator::loadLoopFromWav(const char* path, bool overlay, float gain, bool auto_play)
  {
    if (!path || path[0] == '\0' || std::isnan(gain) || std::isinf(gain))
      return false;

    if (!_fs.isMounted())
    {
      log_e("SynthGenerator: карта пам'яті не примонтована");
      return false;
    }

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || _stop_requested || !_dsp || !_dsp->loop_buf)
    {
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }
    ++_active_io_count;
    SemaphoreHandle_t io_mux = _io_mutex;
    portEXIT_CRITICAL(&_state_mux);

    const float clamped_gain = synthClampFloat(gain, 0.0f, MAX_WAV_LOAD_GAIN);
    xSemaphoreTake(io_mux, portMAX_DELAY);

    portENTER_CRITICAL(&_state_mux);
    const bool aborted_early = _stop_requested || !_dsp || !_dsp->loop_buf;
    portEXIT_CRITICAL(&_state_mux);

    if (aborted_early)
    {
      __endLoopIo(io_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    const size_t file_size = _fs.getFileSize(path);
    FILE* file = (file_size >= sizeof(WavFileHeader)) ? _fs.openFile(path, FILE_READ_BINARY) : nullptr;
    if (!file)
    {
      log_e("SynthGenerator: WAV-файл відсутній або не відкривається (%s)", path);
      __endLoopIo(io_mux);
      return false;
    }

    WavRiffHeader riff{};
    const bool header_ok = _fs.readFromFileExact(file, &riff, sizeof(riff), 0u) &&
        (memcmp(riff.riff_id, WAV_RIFF_ID, sizeof(riff.riff_id)) == 0) &&
        (memcmp(riff.wave_id, WAV_WAVE_ID, sizeof(riff.wave_id)) == 0);

    WavFmtBody fmt{};
    bool has_fmt{false};
    bool has_data{false};
    size_t data_offset{0u};
    size_t data_size{0u};
    size_t pos{sizeof(WavRiffHeader)};

    while (header_ok && pos + sizeof(WavChunkHeader) <= file_size)
    {
      WavChunkHeader chunk{};
      if (!_fs.readFromFileExact(file, &chunk, sizeof(chunk), 0u))
        break;

      pos += sizeof(WavChunkHeader);

      if (memcmp(chunk.id, WAV_FMT_ID, sizeof(chunk.id)) == 0)
      {
        if (chunk.size < sizeof(WavFmtBody) || chunk.size > file_size - pos)
          break;

        if (!_fs.readFromFileExact(file, &fmt, sizeof(fmt), 0u))
          break;

        uint32_t fmt_read = static_cast<uint32_t>(sizeof(fmt));
        if (fmt.audio_format == WAV_FMT_EXTENSIBLE)
        {
          if (chunk.size < 40u)
            break;

          uint8_t ext_buf[24];
          if (!_fs.readFromFileExact(file, ext_buf, sizeof(ext_buf), 0u))
            break;

          fmt_read = 40u;
          uint16_t sub_fmt{0u};
          memcpy(&sub_fmt, ext_buf + 8u, sizeof(uint16_t));
          fmt.audio_format = sub_fmt;
        }

        uint32_t skip = chunk.size - fmt_read;
        if ((chunk.size & 1u) != 0u && pos + chunk.size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += fmt_read + skip;
        has_fmt = true;
        if (has_data)
          break;
      }
      else if (memcmp(chunk.id, WAV_DATA_ID, sizeof(chunk.id)) == 0)
      {
        if (chunk.size > file_size - pos)
          break;

        data_offset = pos;
        data_size = chunk.size;
        has_data = true;
        if (has_fmt)
          break;

        uint32_t skip = static_cast<uint32_t>(data_size);
        if ((chunk.size & 1u) != 0u && pos + data_size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += skip;
      }
      else
      {
        if (chunk.size > file_size - pos)
          break;

        uint32_t skip = chunk.size;
        if ((chunk.size & 1u) != 0u && pos + chunk.size < file_size)
          ++skip;

        if (skip > MAX_SEEK_POS)
          break;

        if (skip > 0u && !_fs.seekPos(file, static_cast<int32_t>(skip), SEEK_CUR))
          break;

        pos += skip;
      }
    }

    const bool fmt_supported = header_ok && has_fmt && has_data &&
        (fmt.num_channels == 1u || fmt.num_channels == 2u) &&
        (fmt.sample_rate >= MIN_SAMPLE_RATE && fmt.sample_rate <= MAX_WAV_SAMPLE_RATE) &&
        ((fmt.audio_format == WAV_FMT_PCM &&
          (fmt.bits_per_sample == 8u || fmt.bits_per_sample == 16u || fmt.bits_per_sample == 24u || fmt.bits_per_sample == 32u)) ||
         (fmt.audio_format == WAV_FMT_IEEE_FLOAT && fmt.bits_per_sample == 32u));

    const uint16_t expected_align = static_cast<uint16_t>(fmt.num_channels * (fmt.bits_per_sample / 8u));
    const uint32_t total_src_frames = (fmt_supported && expected_align > 0u && fmt.block_align == expected_align) ? static_cast<uint32_t>(data_size / fmt.block_align) : 0u;

    if (!fmt_supported || total_src_frames == 0u || data_offset > MAX_SEEK_POS ||
        (_fs.getPos(file) != data_offset && !_fs.seekPos(file, static_cast<int32_t>(data_offset), SEEK_SET)))
    {
      log_e("SynthGenerator: непідтримуваний або порожній WAV (%s)", path);
      _fs.closeFile(file);
      __endLoopIo(io_mux);
      return false;
    }

    uint8_t* raw_buf = static_cast<uint8_t*>(malloc(IO_CHUNK_FRAMES * fmt.block_align));
    float* mix_buf = static_cast<float*>(malloc(IO_CHUNK_FRAMES * 2u * sizeof(float)));
    if (!raw_buf || !mix_buf)
    {
      log_e("SynthGenerator: не вдалося виділити тимчасові буфери читання WAV");
      free(raw_buf);
      free(mix_buf);
      _fs.closeFile(file);
      __endLoopIo(io_mux);
      return false;
    }

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    const uint32_t saved_len = dsp.loop_len_frames;
    const uint32_t saved_pos = dsp.loop_pos_frame;
    const float saved_frac = dsp.loop_pos_frac;
    const LooperState saved_state = dsp.looper_state;
    const uint8_t saved_pending = dsp.pending_loop_cmd;
    dsp.loop_write_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    const uint32_t backup_bytes = saved_len * 2u * sizeof(int16_t);
    int16_t* loop_backup = backup_bytes ? static_cast<int16_t*>(malloc(backup_bytes)) : nullptr;
    if (backup_bytes && !loop_backup)
    {
      log_e("SynthGenerator: не вдалося виділити резервний буфер лупера");
      xSemaphoreTake(_loop_mutex, portMAX_DELAY);
      dsp.loop_write_locked = false;
      portENTER_CRITICAL(&_state_mux);
      dsp.snap_loop_io_busy = false;
      portEXIT_CRITICAL(&_state_mux);
      xSemaphoreGive(_loop_mutex);
      free(raw_buf);
      free(mix_buf);
      _fs.closeFile(file);
      __endLoopIo(io_mux);
      return false;
    }

    if (backup_bytes)
      memcpy(loop_backup, dsp.loop_buf, backup_bytes);

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    dsp.pending_loop_cmd = 0u;
    if (dsp.looper_state == LooperState::RECORDING)
      __finishLoopRecording(LooperState::PLAYING);

    const bool do_overlay = overlay && (dsp.loop_len_frames >= SYNTH_MIN_LOOP_FRAMES);
    const uint32_t existing_len = do_overlay ? dsp.loop_len_frames : 0u;
    if (!do_overlay)
    {
      dsp.looper_state = LooperState::STOPPED;
      dsp.loop_len_frames = 0u;
      dsp.loop_pos_frame = 0u;
      dsp.loop_pos_frac = 0.0f;
    }

    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_pending = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    bool io_error{false};
    uint32_t dst_frame{0u};
    const uint32_t max_frames = dsp.max_loop_frames;

    if (fmt.sample_rate == _sample_rate)
    {
      uint32_t src_left = total_src_frames;
      while (src_left > 0u && dst_frame < max_frames)
      {
        portENTER_CRITICAL(&_state_mux);
        const bool stopping = _stop_requested;
        portEXIT_CRITICAL(&_state_mux);
        if (stopping)
        {
          io_error = true;
          break;
        }

        uint32_t batch = (src_left < IO_CHUNK_FRAMES) ? src_left : IO_CHUNK_FRAMES;
        if (batch > max_frames - dst_frame)
          batch = max_frames - dst_frame;

        const size_t bytes_to_read = static_cast<size_t>(batch) * fmt.block_align;
        if (!_fs.readFromFileExact(file, raw_buf, bytes_to_read, 0u))
        {
          io_error = true;
          break;
        }

        const uint8_t* ptr = raw_buf;
        for (uint32_t i{0u}; i < batch; ++i)
        {
          float l{0.0f};
          float r{0.0f};
          decodeWavFrame(ptr, fmt, l, r);
          mix_buf[i * 2u] = l * clamped_gain;
          mix_buf[i * 2u + 1u] = r * clamped_gain;
          ptr += fmt.block_align;
        }

        __commitWavChunk(mix_buf, dst_frame, batch, do_overlay, existing_len);
        dst_frame += batch;
        src_left -= batch;
      }
    }
    else
    {
      const bool use_aa_lpf = (fmt.sample_rate > _sample_rate);
      const float aa_alpha = use_aa_lpf ? synthClampFloat(1.0f - expf(-SYNTH_TWO_PI_F * (0.42f * static_cast<float>(_sample_rate)) / static_cast<float>(fmt.sample_rate)), 0.05f, 1.0f) : 1.0f;
      float aa_l{0.0f};
      float aa_r{0.0f};
      uint32_t raw_pos{0u};
      uint32_t raw_count{0u};
      uint32_t file_frames_left{total_src_frames};

      auto readNextFrame = [&](float& out_l, float& out_r) -> bool
      {
        if (raw_pos >= raw_count)
        {
          portENTER_CRITICAL(&_state_mux);
          const bool stopping = _stop_requested;
          portEXIT_CRITICAL(&_state_mux);
          if (stopping)
          {
            io_error = true;
            return false;
          }

          if (file_frames_left == 0u)
            return false;

          const uint32_t to_read = (file_frames_left < IO_CHUNK_FRAMES) ? file_frames_left : IO_CHUNK_FRAMES;
          if (!_fs.readFromFileExact(file, raw_buf, static_cast<size_t>(to_read) * fmt.block_align, 0u))
          {
            io_error = true;
            return false;
          }

          file_frames_left -= to_read;
          raw_count = to_read;
          raw_pos = 0u;
        }

        decodeWavFrame(raw_buf + raw_pos * fmt.block_align, fmt, out_l, out_r);
        if (use_aa_lpf)
        {
          aa_l += (out_l - aa_l) * aa_alpha;
          aa_r += (out_r - aa_r) * aa_alpha;
          out_l = aa_l;
          out_r = aa_r;
        }
        ++raw_pos;
        return true;
      };

      float s0_l{0.0f};
      float s0_r{0.0f};
      float s1_l{0.0f};
      float s1_r{0.0f};
      bool has_next{false};

      if (readNextFrame(s0_l, s0_r))
      {
        has_next = readNextFrame(s1_l, s1_r);
        if (!has_next)
        {
          s1_l = s0_l;
          s1_r = s0_r;
        }

        const uint32_t step_int = fmt.sample_rate / _sample_rate;
        const uint32_t step_rem = fmt.sample_rate % _sample_rate;
        uint32_t rem_acc{0u};
        uint32_t cur_idx{0u};
        uint32_t target_idx{0u};
        uint32_t mix_count{0u};

        while (dst_frame + mix_count < max_frames && !io_error)
        {
          bool exhausted{false};
          while (cur_idx < target_idx)
          {
            if (!has_next)
            {
              exhausted = true;
              break;
            }

            s0_l = s1_l;
            s0_r = s1_r;
            ++cur_idx;
            if (!readNextFrame(s1_l, s1_r))
            {
              s1_l = s0_l;
              s1_r = s0_r;
              has_next = false;
            }
          }

          if (exhausted || io_error)
            break;

          const float frac = static_cast<float>(rem_acc) * dsp.inv_sample_rate;
          mix_buf[mix_count * 2u] = (s0_l + (s1_l - s0_l) * frac) * clamped_gain;
          mix_buf[mix_count * 2u + 1u] = (s0_r + (s1_r - s0_r) * frac) * clamped_gain;
          ++mix_count;

          if (mix_count >= IO_CHUNK_FRAMES)
          {
            __commitWavChunk(mix_buf, dst_frame, mix_count, do_overlay, existing_len);
            dst_frame += mix_count;
            mix_count = 0u;
          }

          target_idx += step_int;
          rem_acc += step_rem;
          if (rem_acc >= _sample_rate)
          {
            rem_acc -= _sample_rate;
            ++target_idx;
          }
        }

        if (!io_error && mix_count > 0u)
        {
          __commitWavChunk(mix_buf, dst_frame, mix_count, do_overlay, existing_len);
          dst_frame += mix_count;
        }
      }
      else
      {
        io_error = true;
      }
    }

    free(raw_buf);
    free(mix_buf);
    _fs.closeFile(file);

    const bool result = !io_error && (do_overlay ? dst_frame > 0u : dst_frame >= SYNTH_MIN_LOOP_FRAMES);
    if (!result && backup_bytes)
      memcpy(dsp.loop_buf, loop_backup, backup_bytes);

    free(loop_backup);
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (result)
    {
      if (do_overlay)
      {
        if (dst_frame > existing_len)
          dsp.loop_len_frames = dst_frame;

        __applyLoopSeamFade();

        if (auto_play && dsp.looper_state == LooperState::STOPPED)
          dsp.looper_state = LooperState::PLAYING;
      }
      else
      {
        dsp.loop_len_frames = dst_frame;
        dsp.loop_pos_frame = 0u;
        dsp.loop_pos_frac = 0.0f;
        portENTER_CRITICAL(&_state_mux);
        dsp.loop_base_bpm = dsp.target.bpm;
        portEXIT_CRITICAL(&_state_mux);
        __applyLoopSeamFade();
        dsp.looper_state = auto_play ? LooperState::PLAYING : LooperState::STOPPED;
      }
    }
    else
    {
      dsp.loop_len_frames = saved_len;
      dsp.loop_pos_frame = saved_pos;
      dsp.loop_pos_frac = saved_frac;
      dsp.looper_state = saved_state;
      dsp.pending_loop_cmd = saved_pending;
    }

    dsp.loop_write_locked = false;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_looper_state = dsp.looper_state;
    dsp.snap_loop_len_frames = dsp.loop_len_frames;
    dsp.snap_loop_pos_frame = dsp.loop_pos_frame;
    dsp.snap_loop_pending = dsp.pending_loop_cmd != 0u;
    dsp.snap_loop_io_busy = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    __endLoopIo(io_mux);

    if (!result)
      log_e("SynthGenerator: помилка завантаження WAV-доріжки (%s)", path);

    return result;
  }

  bool SynthGenerator::saveLoopToWav(const char* path)
  {
    if (!path || path[0] == '\0')
      return false;

    if (!_fs.isMounted())
    {
      log_e("SynthGenerator: карта пам'яті не примонтована");
      return false;
    }

    portENTER_CRITICAL(&_state_mux);
    if (!_is_inited || _stop_requested || !_dsp || !_dsp->loop_buf)
    {
      portEXIT_CRITICAL(&_state_mux);
      return false;
    }
    ++_active_io_count;
    SemaphoreHandle_t io_mux = _io_mutex;
    portEXIT_CRITICAL(&_state_mux);

    xSemaphoreTake(io_mux, portMAX_DELAY);

    portENTER_CRITICAL(&_state_mux);
    const bool aborted_early = _stop_requested || !_dsp || !_dsp->loop_buf;
    portEXIT_CRITICAL(&_state_mux);

    if (aborted_early)
    {
      __endLoopIo(io_mux);
      return false;
    }

    DspState& dsp = *_dsp;
    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    if (dsp.looper_state == LooperState::RECORDING || dsp.loop_len_frames < SYNTH_MIN_LOOP_FRAMES)
    {
      const bool is_rec = (dsp.looper_state == LooperState::RECORDING);
      xSemaphoreGive(_loop_mutex);
      __endLoopIo(io_mux);
      log_e("SynthGenerator: %s", is_rec ? WAV_SAVE_RECORDING_ERROR : WAV_SAVE_EMPTY_ERROR);
      return false;
    }

    const uint32_t save_frames = dsp.loop_len_frames;
    dsp.loop_read_locked = true;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = true;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    int16_t* io_buf = static_cast<int16_t*>(malloc(IO_CHUNK_FRAMES * 2u * sizeof(int16_t)));
    bool ok{false};

    if (io_buf)
    {
      FILE* file = _fs.openFile(path, FILE_WRITE_BINARY);
      if (file)
      {
        const uint32_t data_bytes = save_frames * 2u * sizeof(int16_t);
        WavFileHeader hdr{};
        memcpy(hdr.riff_id, WAV_RIFF_ID, sizeof(hdr.riff_id));
        hdr.riff_size = 36u + data_bytes;
        memcpy(hdr.wave_id, WAV_WAVE_ID, sizeof(hdr.wave_id));
        memcpy(hdr.fmt_id, WAV_FMT_ID, sizeof(hdr.fmt_id));
        hdr.fmt_size = 16u;
        hdr.audio_format = WAV_FMT_PCM;
        hdr.num_channels = 2u;
        hdr.sample_rate = _sample_rate;
        hdr.block_align = 4u;
        hdr.byte_rate = _sample_rate * hdr.block_align;
        hdr.bits_per_sample = 16u;
        memcpy(hdr.data_id, WAV_DATA_ID, sizeof(hdr.data_id));
        hdr.data_size = data_bytes;

        ok = (_fs.writeToFile(file, &hdr, sizeof(hdr)) == sizeof(hdr));

        uint32_t frame_pos{0u};
        while (ok && frame_pos < save_frames)
        {
          portENTER_CRITICAL(&_state_mux);
          const bool stopping = _stop_requested;
          portEXIT_CRITICAL(&_state_mux);
          if (stopping)
          {
            ok = false;
            break;
          }

          const uint32_t remaining = save_frames - frame_pos;
          const uint32_t batch = (remaining < IO_CHUNK_FRAMES) ? remaining : IO_CHUNK_FRAMES;
          const uint32_t total_samples = batch * 2u;
          const size_t batch_bytes = static_cast<size_t>(total_samples) * sizeof(int16_t);

          xSemaphoreTake(_loop_mutex, portMAX_DELAY);
          memcpy(io_buf, dsp.loop_buf + frame_pos * 2u, batch_bytes);
          xSemaphoreGive(_loop_mutex);

          for (uint32_t i{0u}; i < total_samples; ++i)
          {
            const float s = static_cast<float>(io_buf[i]) * SYNTH_INV_LOOP_HEADROOM_SCALE;
            io_buf[i] = static_cast<int16_t>(synthSoftLimitUnit(s) * SYNTH_PCM16_MAX_F);
          }

          if (_fs.writeToFile(file, io_buf, batch_bytes) != batch_bytes)
            ok = false;

          frame_pos += batch;
        }

        _fs.closeFile(file);
        if (!ok)
          _fs.rmFile(path);
      }
      free(io_buf);
    }
    else
    {
      log_e("SynthGenerator: не вдалося виділити тимчасовий буфер запису WAV");
    }

    xSemaphoreTake(_loop_mutex, portMAX_DELAY);
    dsp.loop_read_locked = false;
    portENTER_CRITICAL(&_state_mux);
    dsp.snap_loop_io_busy = false;
    portEXIT_CRITICAL(&_state_mux);
    xSemaphoreGive(_loop_mutex);

    __endLoopIo(io_mux);

    if (!ok)
      log_e("SynthGenerator: не вдалося зберегти WAV-файл (%s)", path);

    return ok;
  }
}  // namespace pixeler
