#include "config/config.hpp"

#if JME_ENABLED

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "Machine.h"
#include "config/config.hpp"
#include "lib/audio/decoder/amr_decoder/AmrDecoder.h"
#include "lib/audio/wav/WavDecoder.h"
#include "lib/synth/SynthGenerator.h"

namespace pixeler::jme
{
  static constexpr NoteTimbre MIDI_TIMBRES[] = {
      NoteTimbre::PIANO, NoteTimbre::MALLET, NoteTimbre::ORGAN, NoteTimbre::GUITAR,
      NoteTimbre::BASS, NoteTimbre::STRINGS, NoteTimbre::ENSEMBLE, NoteTimbre::BRASS,
      NoteTimbre::REED, NoteTimbre::PIPE, NoteTimbre::SYNTH_LEAD, NoteTimbre::SYNTH_PAD,
      NoteTimbre::SYNTH_FX, NoteTimbre::ETHNIC, NoteTimbre::PERCUSSIVE, NoteTimbre::SOUND_EFFECTS};
  static constexpr std::string_view MEDIA_ERROR = "javax/microedition/media/MediaException";
  static constexpr std::string_view INVALID_STATE = "java/lang/IllegalStateException";
  static constexpr std::string_view INVALID_ARGUMENT = "java/lang/IllegalArgumentException";
  static constexpr uint32_t WAV_OUTPUT_RATE = 32000;
  static constexpr uint16_t WAV_BATCH_FRAMES = 128;
  static constexpr uint32_t MAX_TRACKS = 16;
  static constexpr uint32_t EVENT_SIZE = 7;
  static constexpr uint32_t UNREALIZED = 100;
  static constexpr uint32_t REALIZED = 200;
  static constexpr uint32_t PREFETCHED = 300;
  static constexpr uint32_t STARTED = 400;
  static constexpr uint8_t AMR_FRAME_BYTES[] = {13, 14, 16, 18, 20, 21, 27, 32, 6, 0, 0, 0, 0, 0, 0, 1};

  enum PlayerField : uint8_t
  {
    STATE,
    EVENTS,
    USED,
    DURATION,
    POSITION,
    LOOPS,
    LISTENER,
    FORMAT,
    DATA_START,
    WAV_RATE,
    WAV_LAYOUT,
    VOLUME
  };

  struct MidiTrack
  {
    const uint8_t* cursor;
    const uint8_t* end;
    uint32_t tick;
    uint8_t status;
  };

  static bool variableLength(MidiTrack& track, uint32_t& value)
  {
    value = 0;
    for (unsigned i = 0; i < 4 && track.cursor < track.end; ++i)
    {
      const uint8_t byte = *track.cursor++;
      value = (value << 7) | (byte & 127);
      if (!(byte & 128))
        return true;
    }
    return false;
  }

  static bool decodeMidi(const uint8_t* data, uint32_t size, uint8_t* events, uint32_t capacity, uint32_t& used, uint32_t& duration)
  {
    if (size < 14 || memcmp(data, "MThd\0\0\0\6", 8))
      return false;

    const uint16_t format = (data[8] << 8) | data[9];
    const uint16_t count = (data[10] << 8) | data[11];
    const uint16_t division = (data[12] << 8) | data[13];
    if (format > 1 || !count || count > MAX_TRACKS || (!format && count != 1) || !division || (division & 0x8000))
      return false;

    MidiTrack tracks[MAX_TRACKS]{};
    uint32_t offset = 14;
    for (uint16_t i = 0; i < count; ++i)
    {
      const uint8_t* chunk = data + offset;
      if (size - offset < 8 || memcmp(chunk, "MTrk", 4))
        return false;

      const uint32_t length = (static_cast<uint32_t>(chunk[4]) << 24) | (chunk[5] << 16) | (chunk[6] << 8) | chunk[7];
      offset += 8;
      if (length > size - offset)
        return false;

      MidiTrack& track = tracks[i];
      track.cursor = data + offset;
      offset += length;
      track.end = data + offset;
      if (!variableLength(track, track.tick) || track.cursor == track.end)
        return false;
    }

    uint32_t tempo = 500000;
    uint32_t tick = 0;
    uint32_t remainder = 0;
    while (true)
    {
      MidiTrack* track = nullptr;
      for (uint16_t i = 0; i < count; ++i)
        if (tracks[i].cursor < tracks[i].end && (!track || tracks[i].tick < track->tick))
          track = &tracks[i];

      if (!track)
        return duration != 0;

      // Усі доріжки SMF 1 використовують спільну карту темпу.
      const uint64_t elapsed = static_cast<uint64_t>(track->tick - tick) * tempo + remainder;
      if (elapsed / division > UINT32_MAX - duration)
        return false;

      duration += elapsed / division;
      remainder = elapsed % division;
      tick = track->tick;
      const uint8_t*& p = track->cursor;
      if (*p & 128)
        track->status = *p++;

      const uint8_t status = track->status;
      if (status == 0xff || status == 0xf0 || status == 0xf7)
      {
        if (p == track->end)
          return false;

        const uint8_t meta = status == 0xff ? *p++ : 0;
        uint32_t length;
        if (!variableLength(*track, length) || length > static_cast<uint32_t>(track->end - p))
          return false;

        if (meta == 0x51)
        {
          if (length != 3)
            return false;

          tempo = (p[0] << 16) | (p[1] << 8) | p[2];
          if (!tempo)
            return false;
        }
        p += length;
        track->status = 0;
        if (meta == 0x2f)
        {
          if (length)
            return false;

          p = track->end;
          continue;
        }
      }
      else
      {
        const uint8_t kind = status >> 4;
        const int length = kind == 12 || kind == 13 ? 1 : 2;
        if (kind < 8 || kind == 15 || track->end - p < length || p[0] > 127 || (length == 2 && p[1] > 127))
          return false;

        if (kind == 8 || kind == 9 || kind == 12 || (kind == 11 && (p[0] == 7 || p[0] == 11)))
        {
          if (capacity - used < EVENT_SIZE)
            return false;

          memcpy(events + used, &duration, sizeof(duration));
          events[used + 4] = p[0];
          events[used + 5] = status;
          events[used + 6] = length == 2 ? p[1] : 0;
          used += EVENT_SIZE;
        }
        p += length;
      }

      uint32_t delta;
      if (!variableLength(*track, delta) || p == track->end || delta > UINT32_MAX - tick)
        return false;

      track->tick = tick + delta;
    }
  }

  static uint32_t eventTime(const uint8_t* event)
  {
    uint32_t time;
    memcpy(&time, event, sizeof(time));
    return time;
  }

  void Machine::stopMidi(const char* event)
  {
    if (_player.kind != Kind::OBJECT)
      return;

    Slot* fields = _heap.field(_player, 0);
    fields[STATE].bits = PREFETCHED;
    fields[POSITION].bits = std::min<uint64_t>(_now * 1000 - _midi_start, fields[DURATION].bits);
#if JME_MIDI_LOG_ENABLED
    log_i("JME: MIDI %s position=%u ms", event ? event : "closed", fields[POSITION].bits / 1000);
#endif
    if (_synth)
      _synth->stopAllSound();

    std::fill(std::begin(_midi_voices), std::end(_midi_voices), MidiVoice{});
    _midi_next_voice = 0;

    if (event && fields[LISTENER].kind == Kind::OBJECT && _media_events.size() < 8)
      _media_events.push_back({_player, fields[LISTENER], event});

    _player = {};
  }

  void Machine::updateMidi()
  {
    Slot* fields = _heap.field(_player, 0);
    const uint32_t duration = fields[DURATION].bits;
    const uint64_t now = _now * 1000;
    if (now - _midi_start >= duration)
    {
      const uint64_t completed = (now - _midi_start) / duration;
      if (_midi_loops != UINT32_MAX)
      {
        if (completed >= _midi_loops)
        {
          stopMidi("endOfMedia");
          return;
        }
        _midi_loops -= completed;
      }
      if (_synth)
        _synth->stopAllSound();

      std::fill(std::begin(_midi_voices), std::end(_midi_voices), MidiVoice{});
      std::fill(std::begin(_midi_volume), std::end(_midi_volume), 100);
      std::fill(std::begin(_midi_expression), std::end(_midi_expression), 127);
      std::fill(std::begin(_midi_program), std::end(_midi_program), 0);
      _midi_next_voice = 0;
      _midi_start += completed * duration;
      _midi_index = 0;
    }

    const uint32_t time = now - _midi_start;
    fields[POSITION].bits = time;
    if (!_synth)
      return;

    uint32_t capacity = 0;
    const uint8_t* events = _heap.bytes(fields[EVENTS], capacity);
    // Залишаємо місце в черзі синтезатора для зупинки та зміни програвача.
    const uint32_t end = std::min(fields[USED].bits, _midi_index + 24 * EVENT_SIZE);
    while (_midi_index < end && eventTime(events + _midi_index) <= time)
    {
      if (_synth->commandSlotsFree() < 10)
        break;

      const uint8_t pitch = events[_midi_index + 4];
      const uint8_t status = events[_midi_index + 5];
      const uint8_t channel = status & 15;
      const uint8_t velocity = events[_midi_index + 6];
      const uint8_t kind = status >> 4;
      if (kind == 12)
      {
        _midi_program[channel] = pitch;
        _midi_index += EVENT_SIZE;
        continue;
      }
      if (kind == 11)
      {
        (pitch == 7 ? _midi_volume[channel] : _midi_expression[channel]) = velocity;
        for (uint8_t i = 0; i < std::size(_midi_voices); ++i)
          if (_midi_voices[i].active && _midi_voices[i].channel == channel)
            _synth->setNoteLevel(i, _midi_voices[i].velocity * _midi_volume[channel] * _midi_expression[channel] * (1.0f / (127.0f * 127.0f * 127.0f)));
        _midi_index += EVENT_SIZE;
        continue;
      }

      const bool note_on = kind == 9 && velocity;
      DrumType drum;
      bool mapped = true;
      switch (pitch)
      {
        case 35:
        case 36:
          drum = DrumType::KICK;
          break;
        case 37:
        case 38:
        case 40:
          drum = DrumType::SNARE;
          break;
        case 39:
          drum = DrumType::CLAP;
          break;
        case 42:
        case 44:
        case 54:
        case 70:
          drum = DrumType::CLOSED_HAT;
          break;
        case 46:
        case 49:
        case 51:
        case 52:
        case 55:
        case 57:
        case 59:
          drum = DrumType::OPEN_HAT;
          break;
        case 41:
        case 43:
        case 45:
          drum = DrumType::TOM_LOW;
          break;
        case 47:
        case 48:
        case 50:
          drum = DrumType::TOM_HIGH;
          break;
        case 56:
          drum = DrumType::COWBELL;
          break;
        default:
          mapped = false;
          break;
      }
      if (channel == 9)
      {
        if (note_on && mapped)
          _synth->triggerDrum(drum, velocity * _midi_volume[channel] * _midi_expression[channel] * (1.0f / (127.0f * 127.0f * 127.0f)));
      }
      else
      {
        uint8_t index = 0;
        while (index < std::size(_midi_voices) &&
               (!_midi_voices[index].active || _midi_voices[index].channel != channel || _midi_voices[index].note != pitch))
          ++index;

        if (note_on)
        {
          if (index == std::size(_midi_voices))
          {
            for (uint8_t i = 0; i < std::size(_midi_voices); ++i)
            {
              const uint8_t candidate = (_midi_next_voice + i) % std::size(_midi_voices);
              if (!_midi_voices[candidate].active)
              {
                index = candidate;
                break;
              }
            }
            if (index == std::size(_midi_voices))
              index = _midi_next_voice;
          }
          if (_midi_voices[index].active)
            _synth->noteOff(index);

          _midi_voices[index] = {channel, pitch, velocity, true};
          _midi_next_voice = (index + 1) % std::size(_midi_voices);
          _synth->noteOn(index, 440.0f * exp2f((static_cast<int32_t>(pitch) - 69) / 12.0f));
          const uint8_t program = _midi_program[channel];
          const NoteTimbre timbre = program == 127                 ? NoteTimbre::GUNSHOT :
              program == 119                                       ? NoteTimbre::SOUND_EFFECTS :
              program == 45 || program == 46                       ? NoteTimbre::PLUCKED :
              program == 47                                        ? NoteTimbre::PERCUSSIVE :
              program >= 48 && program <= 51                       ? NoteTimbre::STRINGS :
                                                                     MIDI_TIMBRES[program / 8];
          _synth->setNoteTimbre(index, timbre);
          _synth->setNoteLevel(index, velocity * _midi_volume[channel] * _midi_expression[channel] * (1.0f / (127.0f * 127.0f * 127.0f)));
        }
        else if (index < std::size(_midi_voices))
        {
          _midi_voices[index].active = false;
          _synth->noteOff(index);
        }
      }

      _midi_index += EVENT_SIZE;
    }
  }

  void Machine::stopEffect(const char* event)
  {
    if (_effect_player.kind != Kind::OBJECT)
      return;

    Slot* fields = _heap.field(_effect_player, 0);
    if (fields[FORMAT].bits == 2)
      log_i("JME: WAV %s position=%u ms", event ? event : "closed", fields[POSITION].bits / 1000);
#if JME_MIDI_LOG_ENABLED
    else
      log_i("JME: AMR-NB %s position=%u ms", event ? event : "closed", fields[POSITION].bits / 1000);
#endif
    fields[STATE].bits = PREFETCHED;
    if (_synth)
    {
      if (fields[FORMAT].bits == 2)
        _synth->clearPcm32k();
      else
        _synth->clearPcm8k();
    }
    _amr_decoder.reset();
    if (event && fields[LISTENER].kind == Kind::OBJECT && _media_events.size() < 8)
      _media_events.push_back({_effect_player, fields[LISTENER], event});
    _effect_player = {};
  }

  bool Machine::seekAmr(uint32_t position)
  {
    Slot* fields = _heap.field(_effect_player, 0);
    uint32_t capacity = 0;
    const uint8_t* data = _heap.bytes(fields[EVENTS], capacity);
    _amr_offset = fields[DATA_START].bits;
    _amr_frames = 0;
    if (_synth)
    {
      _synth->clearPcm8k();
      if (!_amr_decoder->init())
        return false;
    }
    while (_amr_frames < position / 20000 && _amr_offset < fields[USED].bits)
    {
      const uint32_t frame_size = AMR_FRAME_BYTES[(data[_amr_offset] >> 3) & 15];
      if (_amr_decoder)
      {
        int16_t samples[160];
        if (_amr_decoder->decode(data + _amr_offset, fields[USED].bits - _amr_offset, samples) != frame_size)
          return false;
      }
      _amr_offset += frame_size;
      ++_amr_frames;
    }
    fields[POSITION].bits = _amr_frames * 20000;
    _effect_start = _now - fields[POSITION].bits / 1000;
    return true;
  }

  void Machine::updateAmr()
  {
    Slot* fields = _heap.field(_effect_player, 0);
    if (!_synth)
    {
      const uint64_t elapsed = (_now - _effect_start) * 1000;
      if (elapsed < fields[DURATION].bits)
      {
        fields[POSITION].bits = elapsed;
        return;
      }
    }
    else
    {
      uint32_t capacity = 0;
      const uint8_t* data = _heap.bytes(fields[EVENTS], capacity);
      if (_amr_offset < fields[USED].bits && _synth->pcm8kQueued() <= 480)
      {
        int16_t samples[160];
        const uint32_t consumed = _amr_decoder->decode(data + _amr_offset, fields[USED].bits - _amr_offset, samples);
        if (!consumed || !_synth->queuePcm8k(samples, 160)) [[unlikely]]
        {
          log_e("JME: помилка декодування або черги AMR");
          stopEffect("stopped");
          return;
        }
#if JME_MIDI_LOG_ENABLED
        if (!_amr_frames)
        {
          int32_t peak = 0;
          for (const int16_t sample : samples)
            peak = std::max(peak, sample < 0 ? -static_cast<int32_t>(sample) : static_cast<int32_t>(sample));

          log_i("JME: AMR-NB first frame peak=%d", static_cast<int>(peak));
        }
#endif
        _amr_offset += consumed;
        ++_amr_frames;
      }
      const uint32_t queued = _synth->pcm8kQueued();
      fields[POSITION].bits = (_amr_frames * 160 - queued) * 125;
      if (_amr_offset < fields[USED].bits || queued)
        return;
    }

    if (_effect_loops == 1)
    {
      fields[POSITION].bits = fields[DURATION].bits;
      stopEffect("endOfMedia");
      return;
    }
    if (_effect_loops != UINT32_MAX)
      --_effect_loops;
    _amr_offset = fields[DATA_START].bits;
    _amr_frames = 0;
    _effect_start = _now;
    fields[POSITION].bits = 0;
    if (_amr_decoder && !_amr_decoder->init()) [[unlikely]]
    {
      log_e("JME: не вдалося повторно ініціалізувати AMR");
      stopEffect("stopped");
    }
  }

  void Machine::updateEffect()
  {
    if (_heap.field(_effect_player, FORMAT)->bits == 2)
      updateWav();
    else
      updateAmr();
  }

  void Machine::seekWav(uint32_t position)
  {
    Slot* fields = _heap.field(_effect_player, 0);
    const uint32_t rate = fields[WAV_RATE].bits;
    const uint32_t layout = fields[WAV_LAYOUT].bits;
    const uint32_t stride = ((layout >> 8) & 0xff) * ((layout & 0xff) / 8);
    const uint32_t frame = position >= fields[DURATION].bits ? (fields[USED].bits - fields[DATA_START].bits) / stride : (static_cast<uint64_t>(position) * rate) / 1000000;
    _wav_frame = frame;
    _wav_phase = 0;
    _wav_emitted = 0;
    _wav_base_us = position >= fields[DURATION].bits ? fields[DURATION].bits :
                                                       (static_cast<uint64_t>(frame) * 1000000) / rate;
    fields[POSITION].bits = _wav_base_us;
    _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
    _effect_start = _now - _wav_base_us / 1000;
    if (_synth)
      _synth->clearPcm32k();
  }

  void Machine::updateWav()
  {
    Slot* fields = _heap.field(_effect_player, 0);
    if (!_synth)
    {
      const uint64_t elapsed = (_now - _effect_start) * 1000;
      if (elapsed < fields[DURATION].bits)
      {
        fields[POSITION].bits = elapsed;
        return;
      }
    }
    else
    {
      const uint32_t layout = fields[WAV_LAYOUT].bits;
      const uint16_t bits = layout & 0xff;
      const uint16_t channels = (layout >> 8) & 0xff;
      const uint16_t format = layout >> 16;
      const uint32_t stride = channels * (bits / 8);
      const uint32_t total = (fields[USED].bits - fields[DATA_START].bits) / stride;
      uint32_t capacity = 0;
      const uint8_t* data = _heap.bytes(fields[EVENTS], capacity);
      if (!data || fields[USED].bits > capacity) [[unlikely]]
      {
        log_e("JME: WAV дані недоступні");
        stopEffect("stopped");
        return;
      }

      while (_wav_frame < total && _synth->pcm32kQueued() <= 1024 - WAV_BATCH_FRAMES)
      {
        int16_t samples[WAV_BATCH_FRAMES * 2];
        uint16_t count = 0;
        while (count < WAV_BATCH_FRAMES && _wav_frame < total)
        {
          const uint8_t* first = data + fields[DATA_START].bits + _wav_frame * stride;
          const uint8_t* second = _wav_frame + 1 < total ? first + stride : first;
          const float fraction = static_cast<float>(_wav_phase) / WAV_OUTPUT_RATE;
          for (uint16_t channel = 0; channel < 2; ++channel)
          {
            const uint32_t offset = (channels == 1 ? 0 : channel) * (bits / 8);
            const float a = WavDecoder::sample(first + offset, format, bits);
            const float b = WavDecoder::sample(second + offset, format, bits);
            const float value = std::clamp(a + (b - a) * fraction, -1.0f, 1.0f);
            samples[count * 2 + channel] = static_cast<int16_t>(value * 32767.0f);
          }
          const uint32_t phase = _wav_phase + fields[WAV_RATE].bits;
          _wav_frame += phase / WAV_OUTPUT_RATE;
          _wav_phase = phase % WAV_OUTPUT_RATE;
          ++count;
        }
        if (!_synth->queuePcm32k(samples, count)) [[unlikely]]
        {
          log_e("JME: не вдалося додати WAV до аудіочерги");
          stopEffect("stopped");
          return;
        }
        _wav_emitted += count;
      }
      const uint32_t queued = _synth->pcm32kQueued();
      fields[POSITION].bits = std::min<uint64_t>(fields[DURATION].bits,
                                                 _wav_base_us + static_cast<uint64_t>(_wav_emitted - queued) * 1000000 / WAV_OUTPUT_RATE);
      if (_wav_frame < total || queued)
        return;
    }

    if (_effect_loops == 1)
    {
      fields[POSITION].bits = fields[DURATION].bits;
      stopEffect("endOfMedia");
      return;
    }
    if (_effect_loops != UINT32_MAX)
      --_effect_loops;
    seekWav(0);
  }

  bool Machine::volumeOp(MemberRef method, uint16_t count)
  {
    const auto [owner, name, signature] = method;
    Slot* args = _slots.get() + _top - count;
    const Slot* control = _heap.field(args[0], 0);
    Slot* fields = control ? _heap.field(control[0], 0) : nullptr;
    if (!fields || fields[VOLUME].kind != Kind::INT)
      return false;

    uint32_t& volume = fields[VOLUME].bits;
    if (name == "setLevel" && signature == "(I)I")
    {
      const int32_t level = std::clamp<int32_t>(static_cast<int32_t>(args[1].bits), 0, 100);
      volume = (volume & 0x100u) | level;
    }
    else if (name == "setMute" && signature == "(Z)V")
    {
      volume = (volume & 0xffu) | (args[1].bits ? 0x100u : 0);
    }
    else if (!((name == "getLevel" && signature == "()I") || (name == "isMuted" && signature == "()Z")))
    {
      return false;
    }

    if (_synth && fields[STATE].bits == STARTED)
    {
      const float level = volume & 0x100u ? 0.0f : (volume & 0xffu) * 0.01f;
      if (control[0].bits == _player.bits && _player.kind == Kind::OBJECT)
        _synth->setSynthLevel(level);
      else if (control[0].bits == _effect_player.bits && _effect_player.kind == Kind::OBJECT)
        _synth->setPcmLevel(level, fields[FORMAT].bits == 2);
    }

    _top -= count;
    if (signature != "(Z)V")
      _slots[_top++] = {name == "isMuted" ? (volume & 0x100u) != 0 : volume & 0xffu, Kind::INT};

    return true;
  }

  bool Machine::mediaOp(MemberRef method, uint16_t count)
  {
    const auto [owner, name, signature] = method;
    Slot* args = _slots.get() + _top - count;
    if (owner == "javax/microedition/media/Manager")
    {
      if (signature != "(Ljava/io/InputStream;Ljava/lang/String;)Ljavax/microedition/media/Player;")
        return false;
      if (args[0].kind == Kind::NIL)
        return raiseException(INVALID_ARGUMENT);

      Slot source = args[0];
      Slot* stream = _heap.field(source, 0);
      while (stream && instanceOf(source, "java/io/DataInputStream"))
      {
        source = stream[0];
        stream = _heap.field(source, 0);
      }

      uint32_t size = 0;
      const uint8_t* data = stream ? _heap.bytes(stream[0], size) : nullptr;
      const uint32_t limit = stream && instanceOf(source, "java/io/ByteArrayInputStream") && stream[2].kind == Kind::INT ? std::min(size, stream[2].bits) : size;
      if (!data || stream[1].kind != Kind::INT || stream[1].bits > limit)
        return raiseException("java/io/IOException");

      const uint32_t offset = stream[1].bits;
      const uint32_t length = limit - offset;
      const auto mime = _heap.stringValue(args[1]);
      const bool amr = length >= 6 && !memcmp(data + offset, "#!AMR\n", 6);
      const bool wav = length >= 12 && !memcmp(data + offset, "RIFF", 4) && !memcmp(data + offset + 8, "WAVE", 4);
      const bool mime_ok = args[1].kind == Kind::NIL ||
          (amr ? mime == u"audio/amr" : wav ? (mime == u"audio/wav" || mime == u"audio/x-wav") :
                                              (mime == u"audio/midi" || mime == u"audio/x-midi"));
      if (length > (wav ? MAX_WAV_BYTES : MAX_MIDI_BYTES) || !mime_ok || (!amr && !wav && length < 14))
      {
        log_i("JME: непідтримуваний аудіоресурс (%s, %u байт)",
              length >= 9 && !memcmp(data + offset, "#!AMR-WB\n", 9) ? "AMR-WB" : "невідомий формат", length);
        return raiseException(MEDIA_ERROR);
      }

      WavInfo wav_info{};
      uint32_t wav_duration = 0;
      if (wav)
      {
        if (!WavDecoder::parse(data + offset, length, wav_info))
        {
          log_i("JME: пошкоджений або непідтримуваний WAV");
          return raiseException(MEDIA_ERROR);
        }
        const uint64_t duration = static_cast<uint64_t>(wav_info.data_size / wav_info.block_align) * 1000000 / wav_info.sample_rate;
        if (!duration || duration > UINT32_MAX)
          return raiseException(MEDIA_ERROR);

        wav_duration = duration;
      }

      uint32_t frames = 0;
      if (amr)
      {
        for (uint32_t pos = offset + 6; pos < limit; ++frames)
        {
          const uint8_t header = data[pos];
          const uint32_t frame_size = AMR_FRAME_BYTES[(header >> 3) & 15];
          if ((header & 0x83) || !frame_size || frame_size > limit - pos || frames >= UINT32_MAX / 20000)
          {
            log_i("JME: некоректний або непідтримуваний кадр AMR-NB на позиції %u", pos - offset);
            return raiseException(MEDIA_ERROR);
          }

          pos += frame_size;
        }
        if (!frames)
        {
          log_i("JME: AMR-NB не містить кадрів");
          return raiseException(MEDIA_ERROR);
        }
      }

      const LoadedClass* type = resolve("javax/microedition/media/Player");
      if (!type)
        return false;

      // Залишаємо потік і новий програвач на стеку до останнього виділення пам'яті.
      args[1] = createObject(*type);
      Slot* fields = _heap.field(args[1], 0);
      if (!fields)
        return false;

      fields[USED] = {0, Kind::INT};
      fields[DURATION] = {0, Kind::INT};
      fields[FORMAT] = {wav ? 2u : amr ? 1u :
                                         0u,
                        Kind::INT};
      fields[DATA_START] = {wav ? offset + wav_info.data_offset : amr ? offset + 6 :
                                                                        0,
                            Kind::INT};
      fields[WAV_RATE] = {wav_info.sample_rate, Kind::INT};
      fields[WAV_LAYOUT] = {(static_cast<uint32_t>(wav_info.format) << 16) |
                                (static_cast<uint32_t>(wav_info.channels) << 8) | wav_info.bits,
                            Kind::INT};
      if (amr || wav)
      {
        fields[EVENTS] = stream[0];
        fields[USED].bits = wav ? offset + wav_info.data_offset + wav_info.data_size : limit;
        fields[DURATION].bits = wav ? wav_duration : frames * 20000;
      }
      else
      {
        fields[EVENTS] = allocate((length / 2) * EVENT_SIZE, 8);
        uint32_t capacity = 0;
        uint8_t* events = _heap.bytes(fields[EVENTS], capacity);
        if (!events)
          return false;

        if (!decodeMidi(data + offset, length, events, capacity, fields[USED].bits, fields[DURATION].bits))
        {
          log_i("JME: некоректний або непідтримуваний MIDI-ресурс");
          return raiseException(MEDIA_ERROR);
        }
      }

      fields[STATE] = {UNREALIZED, Kind::INT};
      fields[POSITION] = {0, Kind::INT};
      fields[LOOPS] = {1, Kind::INT};
      fields[LISTENER] = {0, Kind::NIL};
      fields[VOLUME] = {100, Kind::INT};
#if JME_MIDI_LOG_ENABLED
      if (amr)
        log_i("JME: AMR-NB loaded bytes=%u duration=%u ms", length, fields[DURATION].bits / 1000);
#endif
      if (wav)
        log_i("JME: WAV loaded rate=%u channels=%u bits=%u duration=%u ms", wav_info.sample_rate,
              static_cast<unsigned>(wav_info.channels), static_cast<unsigned>(wav_info.bits), wav_duration / 1000);
      stream[1].bits = limit;
      args[0] = args[1];
      --_top;
      return true;
    }

    Slot* fields = _heap.field(args[0], 0);
    if (!fields || fields[STATE].kind != Kind::INT)
      return false;

    uint32_t& state = fields[STATE].bits;
    if (name == "getState" && signature == "()I")
    {
      args[0] = fields[STATE];
      return true;
    }
    if (name == "getControl" && signature == "(Ljava/lang/String;)Ljavax/microedition/media/Control;")
    {
      if (args[1].kind == Kind::NIL)
        return raiseException("java/lang/NullPointerException");

      const auto name_value = _heap.stringValue(args[1]);
      if (name_value != u"VolumeControl" && name_value != u"javax.microedition.media.control.VolumeControl")
      {
        args[0] = {0, Kind::NIL};
        --_top;
        return true;
      }

      const LoadedClass* type = resolve("javax/microedition/media/control/VolumeControl");
      if (!type)
        return false;

      const Slot control = createObject(*type);
      Slot* owner = _heap.field(control, 0);
      if (!owner)
        return false;

      *owner = args[0];
      args[0] = control;
      --_top;
      return true;
    }
    if (!state && name != "close")
      return raiseException(INVALID_STATE);

    if (name == "setLoopCount" && signature == "(I)V")
    {
      if (state == STARTED)
        return raiseException(INVALID_STATE);
      if (!args[1].bits || (args[1].bits > INT32_MAX && args[1].bits != UINT32_MAX))
        return raiseException(INVALID_ARGUMENT);

      fields[LOOPS] = args[1];
    }
    else if (name == "addPlayerListener" && signature == "(Ljavax/microedition/media/PlayerListener;)V")
    {
      if (args[1].kind == Kind::NIL)
        return raiseException(INVALID_ARGUMENT);

      fields[LISTENER] = args[1];
    }
    else if (name == "removePlayerListener" && signature == "(Ljavax/microedition/media/PlayerListener;)V")
    {
      if (args[1].kind != Kind::NIL && fields[LISTENER].kind == args[1].kind && fields[LISTENER].bits == args[1].bits)
        fields[LISTENER] = {0, Kind::NIL};
    }
    else if (name == "realize" && signature == "()V")
    {
      state = std::max(state, REALIZED);
    }
    else if (name == "prefetch" && signature == "()V")
    {
      state = std::max(state, PREFETCHED);
    }
    else if ((name == "getMediaTime" || name == "getDuration") && signature == "()J")
    {
      args[0] = {0, Kind::LONG_HIGH};
      args[1] = {fields[name == "getDuration" ? DURATION : POSITION].bits, Kind::WIDE_LOW};
      ++_top;
      return true;
    }
    else if (fields[FORMAT].bits == 2 && ((name == "start" && signature == "()V") || (name == "setMediaTime" && signature == "(J)J")))
    {
      const bool seek = name == "setMediaTime";
      if (seek)
      {
        if (state == UNREALIZED)
          return raiseException(INVALID_STATE);

        const int32_t high = args[1].bits;
        const uint32_t requested = high < 0 ? 0 : (high ? fields[DURATION].bits : std::min(args[2].bits, fields[DURATION].bits));
        if (state == STARTED)
          seekWav(requested);
        else
          fields[POSITION].bits = requested;

        args[0] = {0, Kind::LONG_HIGH};
        args[1] = {fields[POSITION].bits, Kind::WIDE_LOW};
        --_top;
        return true;
      }

      if (state != STARTED)
      {
        stopEffect("stopped");
        if (fields[POSITION].bits == fields[DURATION].bits)
          fields[POSITION].bits = 0;

        if (prepareSynth())
        {
          _synth->setMasterVolume(_volume * 0.01f);
          _synth->setPcmLevel(fields[VOLUME].bits & 0x100u ? 0.0f : (fields[VOLUME].bits & 0xffu) * 0.01f, true);
        }

        _effect_player = args[0];
        _effect_loops = fields[LOOPS].bits;
        state = STARTED;
        seekWav(fields[POSITION].bits);
        log_i("JME: WAV started volume=%u%% position=%u ms loops=%d", static_cast<unsigned>(_volume),
              fields[POSITION].bits / 1000, static_cast<int32_t>(_effect_loops));
      }
    }
    else if (fields[FORMAT].bits == 1 && ((name == "start" && signature == "()V") || (name == "setMediaTime" && signature == "(J)J")))
    {
      const bool seek = name == "setMediaTime";
      if (seek)
      {
        if (state == UNREALIZED)
          return raiseException(INVALID_STATE);

        const int32_t high = args[1].bits;
        const uint32_t requested = high < 0 ? 0 : (high ? fields[DURATION].bits : std::min(args[2].bits, fields[DURATION].bits));
        if (state == STARTED)
        {
          if (!seekAmr(requested)) [[unlikely]]
          {
            log_e("JME: не вдалося перемотати AMR-NB");
            stopEffect("stopped");
            return raiseException(MEDIA_ERROR);
          }
        }
        else
        {
          fields[POSITION].bits = (requested / 20000) * 20000;
        }
        args[0] = {0, Kind::LONG_HIGH};
        args[1] = {fields[POSITION].bits, Kind::WIDE_LOW};
        --_top;
        return true;
      }

      if (state != STARTED)
      {
        stopEffect("stopped");
        if (fields[POSITION].bits == fields[DURATION].bits)
          fields[POSITION].bits = 0;

        if (prepareSynth())
        {
          _synth->setMasterVolume(_volume * 0.01f);
          _synth->setPcmLevel(fields[VOLUME].bits & 0x100u ? 0.0f : (fields[VOLUME].bits & 0xffu) * 0.01f, false);
          _amr_decoder = std::make_unique<AmrDecoder>();
        }
        _effect_player = args[0];
        _effect_loops = fields[LOOPS].bits;
        state = STARTED;
        if (!seekAmr(fields[POSITION].bits)) [[unlikely]]
        {
          log_e("JME: не вдалося запустити декодер AMR-NB");
          stopEffect("stopped");
          return raiseException(MEDIA_ERROR);
        }
#if JME_MIDI_LOG_ENABLED
        log_i("JME: AMR-NB started volume=%u%% position=%u ms loops=%d", static_cast<unsigned>(_volume),
              fields[POSITION].bits / 1000, static_cast<int32_t>(_effect_loops));
#endif
      }
    }
    else if ((name == "start" && signature == "()V") || (name == "setMediaTime" && signature == "(J)J"))
    {
      const bool seek = name == "setMediaTime";
      uint32_t& position = fields[POSITION].bits;
      if (seek)
      {
        if (state == UNREALIZED)
          return raiseException(INVALID_STATE);

        const int32_t high = args[1].bits;
        position = high < 0 ? 0 : (high ? fields[DURATION].bits : std::min(args[2].bits, fields[DURATION].bits));
      }
      else if (state != STARTED)
      {
        if (position == fields[DURATION].bits)
          position = 0;

        stopMidi("stopped");
        _tone_duration = 0;
        if (prepareSynth())
        {
          _synth->stopAllSound();
          _synth->setMasterVolume(_volume * 0.01f);
          _synth->setSynthLevel(fields[VOLUME].bits & 0x100u ? 0.0f : (fields[VOLUME].bits & 0xffu) * 0.01f);
        }
        _player = args[0];
        _midi_loops = fields[LOOPS].bits;
        state = STARTED;
#if JME_MIDI_LOG_ENABLED
        log_i("JME: MIDI started volume=%u%% duration=%u ms loops=%d", static_cast<unsigned>(_volume),
              fields[DURATION].bits / 1000, static_cast<int32_t>(_midi_loops));
#endif
      }
      else
      {
        --_top;
        return true;
      }

      if (state == STARTED)
      {
        if (seek && _synth)
          _synth->stopAllSound();

        std::fill(std::begin(_midi_voices), std::end(_midi_voices), MidiVoice{});
        std::fill(std::begin(_midi_volume), std::end(_midi_volume), 100);
        std::fill(std::begin(_midi_expression), std::end(_midi_expression), 127);
        std::fill(std::begin(_midi_program), std::end(_midi_program), 0);
        _midi_next_voice = 0;
        _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
        _midi_start = _now * 1000 - position;
        _midi_index = 0;
        uint32_t capacity = 0;
        const uint8_t* events = _heap.bytes(fields[EVENTS], capacity);
        while (_midi_index < fields[USED].bits && eventTime(events + _midi_index) < position)
        {
          const uint8_t controller = events[_midi_index + 4];
          const uint8_t status = events[_midi_index + 5];
          if ((status >> 4) == 11 && (controller == 7 || controller == 11))
            (controller == 7 ? _midi_volume[status & 15] : _midi_expression[status & 15]) = events[_midi_index + 6];
          else if ((status >> 4) == 12)
            _midi_program[status & 15] = controller;
          _midi_index += EVENT_SIZE;
        }
      }
      if (seek)
      {
        args[0] = {0, Kind::LONG_HIGH};
        args[1] = {position, Kind::WIDE_LOW};
        --_top;
        return true;
      }
    }
    else if ((name == "stop" || name == "deallocate" || name == "close") && signature == "()V")
    {
      if (state == STARTED)
      {
        if (fields[FORMAT].bits)
          stopEffect(name == "close" ? nullptr : "stopped");
        else
          stopMidi(name == "close" ? nullptr : "stopped");
      }

      if (name == "close")
      {
        fields[EVENTS] = fields[LISTENER] = {0, Kind::NIL};
        state = 0;
      }
      else if (name == "deallocate" && state == PREFETCHED)
      {
        state = REALIZED;
      }
    }
    else
    {
      return false;
    }

    _top -= count;
    return true;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
