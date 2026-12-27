/**
 * @file SynthGenerator.h
 * @brief Поліфонічний синтезатор із драм-машиною, секвенсором, арпеджіатором, ефектами, varispeed-лупером та WAV I/O
 * @details Виводить аудіо через SFML і працює з файлами через _fs.
 */
#pragma once

#include <Arduino.h>

namespace pixeler
{
  /**
   * @brief Форма хвилі осцилятора.
   */
  enum class WaveType : uint8_t
  {
    SINE = 0u,
    TRIANGLE,
    SAW,
    SQUARE,
    PULSE,
    NOISE,
    SUPERSAW
  };

  #pragma push_macro("DEFAULT")
  #undef DEFAULT
  /** @brief Тембр окремого голосу; DEFAULT використовує загальні налаштування синтезатора. */
  enum class NoteTimbre : uint8_t
  {
    DEFAULT,
    GLOBAL = DEFAULT,
    STRINGS,
    PIANO,
    MALLET,
    ORGAN,
    GUITAR,
    BASS,
    PLUCKED,
    ENSEMBLE,
    BRASS,
    REED,
    PIPE,
    SYNTH_LEAD,
    SYNTH_PAD,
    SYNTH_FX,
    ETHNIC,
    PERCUSSIVE,
    SOUND_EFFECTS,
    GUNSHOT,
    COUNT
  };
  #pragma pop_macro("DEFAULT")

  /**
   * @brief Режим мультимодального поканального фільтра (TPT SVF).
   */
  enum class FilterType : uint8_t
  {
    BYPASS = 0u,
    LOW_PASS,
    HIGH_PASS,
    BAND_PASS
  };

  /**
   * @brief Поточний стан лупера.
   */
  enum class LooperState : uint8_t
  {
    EMPTY = 0u,
    RECORDING,
    PLAYING,
    OVERDUBBING,
    STOPPED
  };

  /**
   * @brief Ритмічна сітка для квантизації нот, лупера, ділею та темпу арпеджіатора.
   */
  enum class QuantizeGrid : uint8_t
  {
    OFF = 0u,
    STEP_16TH,
    STEP_8TH,
    BEAT,
    BAR
  };

  /**
   * @brief Режим роботи арпеджіатора.
   */
  enum class ArpMode : uint8_t
  {
    OFF = 0u,
    UP,
    DOWN,
    UP_DOWN,
    RANDOM
  };

  /**
   * @brief Ціль модуляції LFO.
   */
  enum class LfoTarget : uint8_t
  {
    OFF = 0u,
    PITCH,
    CUTOFF,
    AMP,
    PULSE_WIDTH
  };

  /**
   * @brief Форма хвилі LFO.
   */
  enum class LfoWave : uint8_t
  {
    SINE = 0u,
    TRIANGLE,
    SQUARE,
    SAMPLE_HOLD
  };

  /**
   * @brief Музичний лад для тональної квантизації MIDI-нот.
   */
  enum class ScaleType : uint8_t
  {
    CHROMATIC = 0u,
    MAJOR,
    MINOR,
    PENTATONIC_MINOR,
    PENTATONIC_MAJOR,
    DORIAN
  };

  /**
   * @brief Інструменти вбудованої драм-машини.
   */
  enum class DrumType : uint8_t
  {
    KICK = 0u,
    SNARE,
    CLOSED_HAT,
    OPEN_HAT,
    CLAP,
    TOM_LOW,
    TOM_HIGH,
    COWBELL
  };

  class SynthGenerator
  {
  public:
    SynthGenerator() = default;
    ~SynthGenerator();

    SynthGenerator(const SynthGenerator&) = delete;
    SynthGenerator& operator=(const SynthGenerator&) = delete;
    SynthGenerator(SynthGenerator&&) = delete;
    SynthGenerator& operator=(SynthGenerator&&) = delete;

    /**
     * @brief Ініціалізує синтезатор, виділяє буфери та запускає аудіо-потік.
     *
     * @param sample_rate Частота дискретизації в Гц (від 8000 до 48000).
     * @param max_loop_sec Максимальна тривалість доріжки лупера в секундах (0 - вимкнути лупер, макс. 120).
     * @return true - Якщо ініціалізацію виконано успішно.
     * @return false - У разі помилки пам'яті або I2S.
     */
    bool init(uint32_t sample_rate = 44100u, uint32_t max_loop_sec = 10u);

    /**
     * @brief Зупиняє аудіо-потік, деактивує I2S-вихід та звільняє пам'ять.
     * У разі таймауту зупинки аудіо-задачі перезапускає пристрій.
     */
    void deinit();

    /**
     * @brief Повертає стан ініціалізації синтезатора.
     *
     * @return true - Якщо синтезатор ініціалізовано.
     * @return false - Інакше.
     */
    bool isInited() const;

    /**
     * @brief Перетворює сире значення АЦП потенціометра у нормалізований діапазон [0.0f, 1.0f]
     * із крайовою мертвою зоною для надійного досягнення 0.0f та 1.0f.
     *
     * @param raw_val Значення з analogRead().
     * @param max_val Максимальне значення АЦП (за замовчуванням 4095).
     * @return float - Нормалізоване значення у межах [0.0f, 1.0f].
     */
    float normalizeAdc(uint16_t raw_val, uint16_t max_val = 4095u) const;

    /**
     * @brief Запускає звучання базової ноти (note_id = 0) з поточною частотою setFrequency().
     * Повторні виклики під час утримання кнопки ігноруються.
     */
    void noteOn();

    /**
     * @brief Запускає звучання ноти з заданим ідентифікатором та частотою.
     * Повторні виклики для вже утримуваного note_id ігноруються.
     *
     * @param note_id Унікальний ідентифікатор кнопки або ноти (0..255).
     * @param freq_hz Частота ноти в Гц.
     */
    void noteOn(uint8_t note_id, float freq_hz);

    /**
     * @brief Змінює гучність активного голосу із заданим ідентифікатором ноти.
     *
     * @param note_id Ідентифікатор ноти.
     * @param level Нормалізована гучність від 0 до 1.
     */
    void setNoteLevel(uint8_t note_id, float level);

    /**
     * @brief Встановлює тембр активного голосу за ідентифікатором ноти.
     *
     * @param note_id Ідентифікатор ноти.
     * @param timbre Тембр голосу.
     */
    void setNoteTimbre(uint8_t note_id, NoteTimbre timbre);

    /**
     * @brief Запускає звучання MIDI-ноти (із застосуванням активного ладу setScale()).
     * Повторні виклики для вже утримуваної ноти ігноруються.
     *
     * @param midi_note Номер MIDI-ноти (0..127, наприклад 60 = C4, 69 = A4).
     */
    void noteOnMidi(uint8_t midi_note);

    /**
     * @brief Переводить базову ноту (note_id = 0) у фазу затухання (Release).
     */
    void noteOff();

    /**
     * @brief Переводить конкретну ноту у фазу затухання (Release).
     *
     * @param note_id Ідентифікатор кнопки або ноти.
     */
    void noteOff(uint8_t note_id);

    /**
     * @brief Переводить MIDI-ноту у фазу затухання (Release).
     *
     * @param midi_note Номер MIDI-ноти (0..127).
     */
    void noteOffMidi(uint8_t midi_note);

    /**
     * @brief Переводить усі активні голоси у фазу затухання та очищає буфери утримання арпеджіатора і квантизації.
     */
    void allNotesOff();

    /**
     * @brief Миттєво глушить усі голоси, ударні та очищає хвости ефектів (доріжку лупера та патерни не видаляє).
     */
    void stopAllSound();

    /**
     * @brief Повертає кількість вільних місць у черзі команд синтезатора.
     *
     * @return Кількість доступних команд або нуль, якщо синтезатор не готовий.
     */
    uint8_t commandSlotsFree() const;

    /**
     * @brief Додає моносемпли 8 кГц до черги для мікшування при частоті виходу 32 кГц.
     *
     * @param samples Семпли PCM16.
     * @param count Кількість семплів.
     * @return true якщо всю порцію додано, false якщо черга заповнена або вихід недоступний.
     */
    bool queuePcm8k(const int16_t* samples, uint16_t count);

    /**
     * @brief Очищає чергу моносемплів.
     */
    void clearPcm8k();

    /**
     * @brief Повертає кількість семплів у черзі.
     *
     * @return Кількість семплів, що ще не передані на вихід.
     */
    uint16_t pcm8kQueued() const;

    /**
     * @brief Додає стереокадри PCM16 32 кГц до спільного аудіовиходу.
     *
     * @param samples Черговані ліві та праві семпли.
     * @param count Кількість стереокадрів.
     * @return true якщо всі кадри додано, false якщо черга заповнена або вихід недоступний.
     */
    bool queuePcm32k(const int16_t* samples, uint16_t count);

    /** @brief Очищає чергу стереокадрів PCM. */
    void clearPcm32k();

    /**
     * @brief Повертає кількість стереокадрів у черзі.
     *
     * @return Кількість кадрів, які ще не передані на вихід.
     */
    uint16_t pcm32kQueued() const;

    /**
     * @brief Встановлює гучність синтезованих голосів незалежно від PCM.
     *
     * @param level Нормалізована гучність від 0 до 1.
     */
    void setSynthLevel(float level);

    /**
     * @brief Встановлює гучність окремої PCM-черги.
     *
     * @param level Нормалізована гучність від 0 до 1.
     * @param stereo true для стерео 32 кГц, false для моно 8 кГц.
     */
    void setPcmLevel(float level, bool stereo);

    /**
     * @brief Синхронно скидає фазу майстер-клоку, крокового секвенсора, драм-секвенсора та позицію лупера на початок такту.
     */
    void resetTransport();

    /**
     * @brief Встановлює базову частоту для noteOn(). Якщо базова нота звучить, плавно змінює її висоту.
     *
     * @param freq_hz Частота в Гц.
     */
    void setFrequency(float freq_hz);

    /**
     * @brief Встановлює форму хвилі осцилятора.
     *
     * @param type Тип хвилі.
     */
    void setWaveType(WaveType type);

    /**
     * @brief Встановлює октавний зсув для всіх голосів.
     *
     * @param octaves Зсув у межах [-3, +3].
     */
    void setOctaveShift(int8_t octaves);

    /**
     * @brief Точне підлаштування висоти звуку (Detune) у межах ±1 півтону із центральною мертвою зоною.
     *
     * @param norm Значення [0.0f, 1.0f] (0.5f - нульовий зсув).
     */
    void setDetune(float norm);

    /**
     * @brief Встановлює ширину імпульсу для хвилі WaveType::PULSE або розкид для WaveType::SUPERSAW.
     *
     * @param norm Значення [0.0f, 1.0f] (5%..95%).
     */
    void setPulseWidth(float norm);

    /**
     * @brief Встановлює рівень суб-осцилятора (-1 октава, синус) для кожного голосу.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - вимкнено).
     */
    void setSubOscLevel(float norm);

    /**
     * @brief Встановлює підмішування білого шуму в кожен голос до фільтра.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - вимкнено).
     */
    void setNoiseLevel(float norm);

    /**
     * @brief Встановлює ширину стерео-рознесення поліфонічних голосів.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - моно по центру).
     */
    void setStereoSpread(float norm);

    /**
     * @brief Перемикає монофонічний режим із легато-портаменто (true) або поліфонічний на 8 голосів (false).
     *
     * @param mono true - моно-режим, false - поліфонія.
     */
    void setMonoMode(bool mono);

    /**
     * @brief Встановлює час плавного переходу висоти ноти (Glide / Portamento).
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - миттєвий перехід).
     */
    void setGlide(float norm);

    /**
     * @brief Встановлює музичний лад і тоніку для автоматичної тональної квантизації noteOnMidi() та секвенсора.
     *
     * @param scale Тип ладу.
     * @param root_note Тоніка (0 = C, 1 = C#, ..., 11 = B).
     */
    void setScale(ScaleType scale, uint8_t root_note = 0u);

    /**
     * @brief Завантажує один із вбудованих тембрів синтезатора (0..7).
     *
     * @param preset_idx Індекс пресету (0-Init Saw, 1-Warm Pad, 2-Acid Bass, 3-Pluck Lead, 4-Retro Square, 5-Supersaw Lead, 6-Sub Bass, 7-Soft Keys).
     */
    void loadSynthPreset(uint8_t preset_idx);

    /**
     * @brief Встановлює час наростання обвідної (Attack).
     *
     * @param norm Значення [0.0f, 1.0f] (2 мс .. 2000 мс).
     */
    void setAttack(float norm);

    /**
     * @brief Встановлює час експоненційного спаду обвідної до рівня утримання (Decay).
     *
     * @param norm Значення [0.0f, 1.0f] (5 мс .. 3000 мс).
     */
    void setDecay(float norm);

    /**
     * @brief Встановлює рівень утримання обвідної (Sustain).
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setSustain(float norm);

    /**
     * @brief Встановлює час плавного експоненційного затухання після відпускання ноти (Release).
     *
     * @param norm Значення [0.0f, 1.0f] (3 мс .. 4000 мс).
     */
    void setRelease(float norm);

    /**
     * @brief Встановлює режим роботи поканального фільтра.
     *
     * @param type Тип фільтра.
     */
    void setFilterType(FilterType type);

    /**
     * @brief Встановлює частоту зрізу фільтра (експоненційна шкала).
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setFilterCutoff(float norm);

    /**
     * @brief Встановлює резонанс фільтра (0.0f - повністю без резонансних коливань).
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setFilterResonance(float norm);

    /**
     * @brief Встановлює глибину модуляції зрізу фільтра обвідною голосу із центральною мертвою зоною.
     *
     * @param norm Значення [0.0f, 1.0f], де 0.5f - без модуляції, > 0.5f - відкриття, < 0.5f - інверсія.
     */
    void setFilterEnvAmount(float norm);

    /**
     * @brief Встановлює ціль модуляції LFO.
     *
     * @param target Ціль LFO (OFF, PITCH, CUTOFF, AMP, PULSE_WIDTH).
     */
    void setLfoTarget(LfoTarget target);

    /**
     * @brief Встановлює форму хвилі LFO.
     *
     * @param wave Форма хвилі LFO.
     */
    void setLfoWave(LfoWave wave);

    /**
     * @brief Встановлює частоту LFO.
     *
     * @param norm Значення [0.0f, 1.0f] (0.1 Гц .. 18 Гц).
     */
    void setLfoRate(float norm);

    /**
     * @brief Встановлює глибину модуляції LFO.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setLfoDepth(float norm);

    /**
     * @brief Встановлює рівень сатурації / овердрайву.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - вимкнено).
     */
    void setDrive(float norm);

    /**
     * @brief Встановлює інтенсивність лоу-фай ефекту Bitcrusher.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - вимкнено).
     */
    void setBitcrush(float norm);

    /**
     * @brief Встановлює підмішування стерео-хорусу.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - вимкнено).
     */
    void setChorusMix(float norm);

    /**
     * @brief Встановлює час затримки ділею (коли setDelaySync() == OFF).
     *
     * @param norm Значення [0.0f, 1.0f] (20 мс .. 950 мс).
     */
    void setDelayTime(float norm);

    /**
     * @brief Вмикає синхронізацію часу ділею з темпом BPM по ритмічній сітці (OFF - ручний час).
     *
     * @param grid Сітка затримки.
     */
    void setDelaySync(QuantizeGrid grid);

    /**
     * @brief Вмикає або вимикає стерео ping-pong режим ділею.
     *
     * @param enabled true - почергові відлуння L/R.
     */
    void setDelayPingPong(bool enabled);

    /**
     * @brief Встановлює рівень зворотного зв'язку ділею.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setDelayFeedback(float norm);

    /**
     * @brief Встановлює підмішування ділею до сигналу.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - ділей вимкнено).
     */
    void setDelayMix(float norm);

    /**
     * @brief Встановлює розмір кімнати (довжину хвоста) реверберації.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setReverbRoomSize(float norm);

    /**
     * @brief Встановлює демпфування високих частот у реверберації.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setReverbDamping(float norm);

    /**
     * @brief Встановлює підмішування стерео-реверберації.
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - реверберація вимкнена).
     */
    void setReverbMix(float norm);

    /**
     * @brief Встановлює загальну гучність виходу синтезатора.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setMasterVolume(float norm);

    /**
     * @brief Встановлює темп майстер-клоку для квантизації, секвенсора, драм-машини, арпеджіатора та метронома.
     *
     * @param bpm Темп у межах [40.0f, 240.0f].
     */
    void setBpm(float bpm);

    /**
     * @brief Встановлює темп майстер-клоку з нормалізованого значення потенціометра [0.0f, 1.0f] (40..240 BPM).
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setBpmNorm(float norm);

    /**
     * @brief Повертає поточний темп майстер-клоку в BPM.
     *
     * @return float
     */
    float getBpm() const;

    /**
     * @brief Реєструє натискання для автоматичного визначення темпу (Tap Tempo) за інтервалами між кліками.
     */
    void tapTempo();

    /**
     * @brief Встановлює свінг (зсув непарних 16-х долей для живого груву).
     *
     * @param norm Значення [0.0f, 1.0f] (0.0f - рівна сітка 50%, 1.0f - сильний свінг 68%).
     */
    void setSwing(float norm);

    /**
     * @brief Вмикає або вимикає вбудований метроном (не записується в лупер та WAV).
     *
     * @param enabled true - увімкнути метроном.
     */
    void setMetronome(bool enabled);

    /**
     * @brief Встановлює гучність кліку метронома.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setMetronomeVolume(float norm);

    /**
     * @brief Встановлює сітку квантизації для живого натискання нот.
     *
     * @param grid Ритмічна сітка (OFF - без квантизації).
     */
    void setNoteQuantize(QuantizeGrid grid);

    /**
     * @brief Встановлює сітку квантизації для команд лупера.
     *
     * @param grid Ритмічна сітка (рекомендується BEAT або BAR; OFF - миттєве спрацювання).
     */
    void setLoopQuantize(QuantizeGrid grid);

    /**
     * @brief Вмикає або зупиняє вбудований мелодичний кроковий секвенсор.
     *
     * @param enabled true - запустити відтворення патерну, false - зупинити.
     */
    void setSeqEnabled(bool enabled);

    /**
     * @brief Вмикає або вимикає живий квантизований запис зіграних нот у кроковий секвенсор.
     *
     * @param enabled true - ноти з noteOn/noteOnMidi автоматично прив'язуються до найближчого кроку.
     */
    void setSeqRecord(bool enabled);

    /**
     * @brief Встановлює довжину патерну секвенсора в 16-х кроках.
     *
     * @param steps Кількість кроків у межах [1, 32] (за замовчуванням 16).
     */
    void setSeqLength(uint8_t steps);

    /**
     * @brief Встановлює відносну тривалість ноти (Gate) для секвенсора та арпеджіатора.
     *
     * @param norm Значення [0.0f, 1.0f] (10%..95% кроку).
     */
    void setSeqGate(float norm);

    /**
     * @brief Встановлює транспонування мелодичного секвенсора на льоту в півтонах.
     *
     * @param semitones Зсув у межах [-24, +24].
     */
    void setSeqTranspose(int8_t semitones);

    /**
     * @brief Записує одну ноту в указаний крок секвенсора (замінює попередній вміст кроку).
     *
     * @param step Індекс кроку (0..31).
     * @param midi_note Номер MIDI-ноти (0..127).
     * @param accent Якщо true - крок звучить із підвищеною гучністю.
     * @return true - Якщо крок оновлено.
     * @return false - Якщо індекс некоректний або синтезатор не ініціалізовано.
     */
    bool setSeqStep(uint8_t step, uint8_t midi_note, bool accent = false);

    /**
     * @brief Вмикає або вимикає плавний перехід висоти (Slide / 303 Glide) на вказаному кроці секвенсора.
     *
     * @param step Індекс кроку (0..31).
     * @param slide true - увімкнути слайд.
     * @return true - Якщо крок оновлено.
     * @return false - Якщо індекс некоректний або синтезатор не ініціалізовано.
     */
    bool setSeqStepSlide(uint8_t step, bool slide);

    /**
     * @brief Додає або видаляє ноту на кроці секвенсора (підтримує до 4 нот одночасно для акордів).
     *
     * @param step Індекс кроку (0..31).
     * @param midi_note Номер MIDI-ноти (0..127).
     * @return true - Якщо операцію виконано.
     * @return false - Якщо індекс некоректний або крок уже заповнений.
     */
    bool toggleSeqStepNote(uint8_t step, uint8_t midi_note);

    /**
     * @brief Очищає всі ноти на вказаному кроці секвенсора.
     *
     * @param step Індекс кроку (0..31).
     */
    void clearSeqStep(uint8_t step);

    /**
     * @brief Очищає весь патерн крокового секвенсора.
     */
    void clearSeq();

    /**
     * @brief Повертає кількість нот, записаних на вказаному кроці секвенсора.
     *
     * @param step Індекс кроку (0..31).
     * @return uint8_t
     */
    uint8_t getSeqStepNoteCount(uint8_t step) const;

    /**
     * @brief Встановлює режим роботи арпеджіатора.
     *
     * @param mode Режим арпеджіатора (OFF - звичайна гра).
     */
    void setArpMode(ArpMode mode);

    /**
     * @brief Встановлює швидкість кроків арпеджіатора відносно майстер-клоку.
     *
     * @param rate Сітка (STEP_16TH, STEP_8TH або BEAT).
     */
    void setArpRate(QuantizeGrid rate);

    /**
     * @brief Встановлює діапазон октав арпеджіатора.
     *
     * @param octaves Кількість октав у межах [1, 3].
     */
    void setArpOctaves(uint8_t octaves);

    /**
     * @brief Вмикає режим утримання (Latch / Hold) для арпеджіатора.
     *
     * @param enabled true - арпеджіатор продовжує грати останній акорд після відпускання клавіш.
     */
    void setArpLatch(bool enabled);

    /**
     * @brief Миттєво запускає обраний ударний інструмент (також записує в крок при активному setDrumRecord()).
     *
     * @param drum Тип ударного інструмента.
     * @param velocity Сила удару у межах [0.0f, 1.0f].
     */
    void triggerDrum(DrumType drum, float velocity = 1.0f);

    /**
     * @brief Вмикає або зупиняє кроковий секвенсор драм-машини.
     *
     * @param enabled true - запустити драм-секвенсор.
     */
    void setDrumEnabled(bool enabled);

    /**
     * @brief Повертає стан відтворення драм-секвенсора.
     *
     * @return true - Якщо драм-секвенсор увімкнено.
     * @return false - Інакше.
     */
    bool isDrumEnabled() const;

    /**
     * @brief Вмикає живий квантизований запис ударів із triggerDrum() у патерн драм-машини.
     *
     * @param enabled true - увімкнути запис.
     */
    void setDrumRecord(bool enabled);

    /**
     * @brief Встановлює довжину патерну драм-машини в 16-х кроках (дозволяє поліритми відносно мелодичного секвенсора).
     *
     * @param steps Кількість кроків у межах [1, 32] (за замовчуванням 16).
     */
    void setDrumLength(uint8_t steps);

    /**
     * @brief Встановлює загальну гучність драм-машини.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setDrumVolume(float norm);

    /**
     * @brief Керує маршрутизацією ударних через ефекти ділею та реверберації.
     *
     * @param enabled true - пропускати ударні через Delay/Reverb; false - чиста суха шина ударних (за замовчуванням).
     */
    void setDrumSendToFx(bool enabled);

    /**
     * @brief Встановлює гучність окремого ударного інструмента.
     *
     * @param drum Тип інструмента.
     * @param norm Значення [0.0f, 1.0f].
     */
    void setDrumTrackVolume(DrumType drum, float norm);

    /**
     * @brief Встановлює висоту налаштування (Tune) окремого ударного інструмента.
     *
     * @param drum Тип інструмента.
     * @param norm Значення [0.0f, 1.0f] (0.5f - базова висота, ±1 октава).
     */
    void setDrumTrackTune(DrumType drum, float norm);

    /**
     * @brief Встановлює тривалість затухання (Decay) окремого ударного інструмента.
     *
     * @param drum Тип інструмента.
     * @param norm Значення [0.0f, 1.0f].
     */
    void setDrumTrackDecay(DrumType drum, float norm);

    /**
     * @brief Вмикає або знімає приглушення (Mute) окремого ударного каналу в секвенсорі.
     *
     * @param drum Тип інструмента.
     * @param muted true - заглушити канал.
     */
    void setDrumTrackMute(DrumType drum, bool muted);

    /**
     * @brief Встановлює стан кроку драм-секвенсора для конкретного інструмента.
     *
     * @param step Індекс кроку (0..31).
     * @param drum Тип інструмента.
     * @param active true - увімкнути удар, false - прибрати.
     * @param accent true - акцентований удар.
     * @return true - Якщо крок оновлено.
     * @return false - У разі некоректних аргументів.
     */
    bool setDrumStep(uint8_t step, DrumType drum, bool active, bool accent = false);

    /**
     * @brief Перемикає удар на вказаному кроці драм-секвенсора.
     *
     * @param step Індекс кроку (0..31).
     * @param drum Тип інструмента.
     * @return true - Якщо операцію виконано.
     * @return false - У разі некоректних аргументів.
     */
    bool toggleDrumStep(uint8_t step, DrumType drum);

    /**
     * @brief Очищає всі кроки для одного ударного інструмента.
     *
     * @param drum Тип інструмента.
     */
    void clearDrumTrack(DrumType drum);

    /**
     * @brief Очищає весь патерн драм-секвенсора.
     */
    void clearDrumPattern();

    /**
     * @brief Завантажує один із вбудованих ритмічних патернів драм-машини (0..5).
     *
     * @param preset_idx Індекс пресету (0-House, 1-BoomBap, 2-Breakbeat, 3-Techno, 4-Synthwave, 5-Electro 808).
     */
    void loadDrumPreset(uint8_t preset_idx);

    /**
     * @brief Повертає 8-бітну маску активних ударних інструментів на вказаному кроці (біт i відповідає DrumType(i)).
     *
     * @param step Індекс кроку (0..31).
     * @return uint8_t
     */
    uint8_t getDrumStepMask(uint8_t step) const;

    /**
     * @brief Повертає 8-бітну маску акцентів ударних інструментів на вказаному кроці.
     *
     * @param step Індекс кроку (0..31).
     * @return uint8_t
     */
    uint8_t getDrumStepAccentMask(uint8_t step) const;

    /**
     * @brief Повертає поточний активний крок драм-секвенсора (0..drum_len-1).
     *
     * @return uint8_t
     */
    uint8_t getCurrentDrumStep() const;

    /**
     * @brief Починає запис нової базової доріжки лупера (з урахуванням setLoopQuantize()).
     *
     * @return true - Якщо команду поставлено в чергу.
     * @return false - Якщо синтезатор не ініціалізовано або лупер вимкнено.
     */
    bool startLoopRecord();

    /**
     * @brief Завершує запис базової доріжки (з урахуванням setLoopQuantize()) та запускає цикл.
     */
    void stopLoopRecord();

    /**
     * @brief Вмикає режим накладання (овердаб) поверх поточної доріжки (при овердабі хід фіксується на 1.0x вперед).
     *
     * @return true - Якщо команду прийнято.
     * @return false - Якщо доріжка порожня або лупер недоступний.
     */
    bool startOverdub();

    /**
     * @brief Вимикає режим накладання та залишає доріжку в циклічному відтворенні.
     */
    void stopOverdub();

    /**
     * @brief Запускає або продовжує циклічне відтворення записаної доріжки.
     */
    void playLoop();

    /**
     * @brief Негайно зупиняє відтворення лупера без видалення доріжки.
     */
    void stopLoop();

    /**
     * @brief Негайно очищає записану доріжку лупера.
     */
    void clearLoop();

    /**
     * @brief Встановлює гучність відтворення доріжки лупера відносно живого сигналу.
     *
     * @param norm Значення [0.0f, 1.0f].
     */
    void setLoopVolume(float norm);

    /**
     * @brief Встановлює коефіцієнт збереження попередніх шарів під час овердабу.
     *
     * @param norm Значення [0.0f, 1.0f] (1.0f - без затухання старих шарів).
     */
    void setOverdubFeedback(float norm);

    /**
     * @brief Встановлює швидкість відтворення лупера (Varispeed) у межах [0.25f, 4.0f] (1.0f - нормальна швидкість).
     *
     * @param speed Множник швидкості відтворення.
     */
    void setLoopSpeed(float speed);

    /**
     * @brief Встановлює швидкість відтворення лупера з потенціометра [0.0f, 1.0f] (0.25x .. 4.0x, 0.5f = 1.0x).
     *
     * @param norm Нормалізоване значення [0.0f, 1.0f].
     */
    void setLoopSpeedNorm(float norm);

    /**
     * @brief Повертає поточну встановлену швидкість відтворення лупера.
     *
     * @return float
     */
    float getLoopSpeed() const;

    /**
     * @brief Вмикає або вимикає зворотне (реверсне) відтворення доріжки лупера.
     *
     * @param reverse true - відтворення задом наперед.
     */
    void setLoopReverse(bool reverse);

    /**
     * @brief Повертає стан реверсного відтворення лупера.
     *
     * @return true - Якщо увімкнено реверс.
     * @return false - Інакше.
     */
    bool isLoopReversed() const;

    /**
     * @brief Прив'язує швидкість відтворення лупера до зміни BPM відносно темпу запису доріжки.
     *
     * @param enabled true - зміна BPM автоматично прискорює/сповільнює доріжку лупера.
     */
    void setLoopSyncToBpm(bool enabled);

    /**
     * @brief Повертає стан прив'язки швидкості лупера до BPM.
     *
     * @return true - Якщо синхронізацію увімкнено.
     * @return false - Інакше.
     */
    bool isLoopSyncToBpm() const;

    /**
     * @brief Завантажує WAV-файл із карти пам'яті в буфер лупера без зупинки синтезатора.
     * Підтримує моно/стерео, PCM 8/16/24/32 біт, IEEE Float 32 біт та автоматичний ресемплінг.
     * Для збереження наявної доріжки в разі помилки потрібна додаткова пам’ять розміром із записану доріжку.
     *
     * @param path Шлях до WAV-файлу без точки монтування (передається у _fs).
     * @param overlay false - замінити доріжку з нуля; true - накласти поверх поточної.
     * @param gain Підсилення завантажуваної доріжки у межах [0.0f, 2.0f].
     * @param auto_play Якщо true - автоматично запускає відтворення лупера після завантаження.
     * @return true - Якщо файл успішно декодовано та завантажено.
     * @return false - У разі помилки файлу, карти пам'яті, формату або нестачі пам'яті.
     */
    bool loadLoopFromWav(const char* path, bool overlay = false, float gain = 1.0f, bool auto_play = true);

    /**
     * @brief Зберігає поточну доріжку лупера на карту пам'яті у форматі 16-бітного стерео WAV на льоту.
     *
     * @param path Шлях до цільового WAV-файлу без точки монтування (передається у _fs).
     * @return true - Якщо файл успішно записано.
     * @return false - Якщо доріжка порожня, карта не примонтована або сталася помилка запису.
     */
    bool saveLoopToWav(const char* path);

    /**
     * @brief Повертає прапор активної файлової операції (читання або запису WAV).
     *
     * @return true - Якщо виконується loadLoopFromWav() або saveLoopToWav().
     * @return false - Інакше.
     */
    bool isLoopIoBusy() const;

    /**
     * @brief Повертає true, якщо команда лупера очікує найближчої межі квантизації.
     *
     * @return true - Команда лупера в очікуванні межі такту/долі.
     * @return false - Інакше.
     */
    bool isLoopQuantizePending() const;

    /**
     * @brief Повертає поточний стан лупера.
     *
     * @return LooperState
     */
    LooperState getLooperState() const;

    /**
     * @brief Повертає тривалість записаної доріжки лупера в мілісекундах (при швидкості 1.0x).
     *
     * @return uint32_t
     */
    uint32_t getLoopDurationMs() const;

    /**
     * @brief Повертає поточний прогрес відтворення або запису лупера у межах [0.0f, 1.0f].
     *
     * @return float
     */
    float getLoopProgress() const;

    /**
     * @brief Повертає поточну долю такту майстер-клоку (0..3) для індикації в GUI.
     *
     * @return uint8_t
     */
    uint8_t getCurrentBeat() const;

    /**
     * @brief Повертає поточний активний крок мелодичного секвенсора (0..seq_len-1).
     *
     * @return uint8_t
     */
    uint8_t getCurrentSeqStep() const;

    /**
     * @brief Повертає кількість активних голосів синтезатора в даний момент.
     *
     * @return uint8_t
     */
    uint8_t getActiveVoiceCount() const;

    /**
     * @brief Повертає згладжений піковий рівень вихідного сигналу [0.0f, 1.0f] для індикатора рівня в GUI.
     *
     * @return float
     */
    float getOutputPeakLevel() const;

  private:
    struct DspState;

    /**
     * @brief Виконує аудіозадачу до запиту зупинки.
     *
     * @param arg Вказівник на екземпляр синтезатора.
     */
    static void __audioTask(void* arg);

    /**
     * @brief Формує аудіоблок і передає його на I2S.
     */
    void __renderAndWriteBlock();

    /**
     * @brief Оновлює стан транспорту, секвенсора, арпеджіатора та ударного патерну на блок.
     *
     * @param[out] metro_trigger_offset Зміщення запуску метроному в семплах або -1.
     * @param[out] metro_trigger_accent Чи є удар метроному акцентованим.
     * @param[out] loop_trigger_offset Зміщення виконання відкладеної команди лупера або -1.
     */
    void __advanceClock(int32_t& metro_trigger_offset, bool& metro_trigger_accent, int32_t& loop_trigger_offset);

    /**
     * @brief Рендерить активні голоси синтезатора, LFO та фільтр у буфер synth_l/synth_r.
     *
     * @return Кількість активних голосів у поточному блоці.
     */
    uint8_t __renderVoices();

    /**
     * @brief Застосовує ланцюг ефектів (drive, bitcrush, chorus, delay, reverb) та підмішує ударні.
     */
    void __processEffects();

    /**
     * @brief Обробляє запис, відтворення та овердаб лупера для поточного блоку.
     *
     * @param loop_trigger_offset Зміщення виконання квантизованої команди лупера або -1.
     */
    void __processLooper(int32_t loop_trigger_offset);

    /**
     * @brief Додає метроном і PCM-потоки, застосовує DC-фільтр, лімітер і готує I2S-буфер.
     *
     * @param metro_trigger_offset Зміщення запуску метроному в семплах або -1.
     * @param metro_trigger_accent Чи є удар метроному акцентованим.
     * @param active_voices Кількість активних голосів для телеметрії.
     */
    void __processMasterOut(int32_t metro_trigger_offset, bool metro_trigger_accent, uint8_t active_voices);

    /**
     * @brief Обробляє команди, отримані аудіозадачею.
     */
    void __processCommands();

    /**
     * @brief Очищає утримувані та відкладені ноти.
     */
    void __clearHeldNotes();

    /**
     * @brief Миттєво зупиняє голоси та очищає буфери ефектів.
     */
    void __stopSound();

    /**
     * @brief Очищає стан і буфери реверберації.
     */
    void __clearReverb();

    /**
     * @brief Скидає транспорт синтезатора та позицію лупера.
     */
    void __resetTransport();

    /**
     * @brief Виконує або ставить у чергу команду лупера.
     *
     * @param cmd_type Тип команди.
     */
    void __processLoopCommand(uint8_t cmd_type);

    /**
     * @brief Запускає ноти, що очікують на межу квантизації.
     */
    void __triggerPendingNotes();

    /**
     * @brief Згладжує параметри аудіоблоку.
     */
    void __smoothParameters();

    /**
     * @brief Запускає голос синтезатора.
     *
     * @param src Джерело ноти.
     * @param id Ідентифікатор ноти.
     * @param freq_hz Частота ноти в герцах.
     * @param vel Гучність ноти.
     * @param auto_off_samples Кількість семплів до автоматичного вимкнення або нуль.
     * @param use_base_freq Чи використовувати базову частоту.
     * @param slide Чи застосовувати плавний перехід висоти.
     */
    void __triggerVoice(uint8_t src, uint8_t id, float freq_hz, float vel, uint32_t auto_off_samples, bool use_base_freq, bool slide);

    /**
     * @brief Переводить відповідні голоси у фазу затухання.
     *
     * @param src Джерело нот.
     * @param id Ідентифікатор ноти або маркер усіх нот джерела.
     */
    void __releaseVoice(uint8_t src, int32_t id);

    /**
     * @brief Запускає ударний інструмент.
     *
     * @param drum_idx Індекс інструмента.
     * @param vel Сила удару.
     */
    void __triggerDrum(uint8_t drum_idx, float vel);

    /**
     * @brief Формує стереоблок ударних.
     *
     * @param[out] out_l Лівий канал.
     * @param[out] out_r Правий канал.
     * @param frames Кількість аудіокадрів.
     */
    void __renderDrums(float* out_l, float* out_r, uint32_t frames);

    /**
     * @brief Застосовує команду переходу стану лупера.
     *
     * @param cmd_type Тип команди.
     */
    void __executeLoopTransition(uint8_t cmd_type);

    /**
     * @brief Завершує запис лупера та переходить у заданий стан, якщо доріжка достатньо довга.
     *
     * @param next_state Стан після успішного завершення запису.
     */
    void __finishLoopRecording(LooperState next_state);

    /**
     * @brief Згладжує краї записаної доріжки лупера.
     */
    void __applyLoopSeamFade();

    /**
     * @brief Записує декодований фрагмент WAV у буфер лупера.
     *
     * @param stereo_chunk Вхідні стереосемпли.
     * @param dst_frame Початковий кадр у буфері лупера.
     * @param count Кількість кадрів.
     * @param overlay Чи накладати фрагмент на наявну доріжку.
     * @param existing_len Довжина наявної доріжки в кадрах.
     */
    void __commitWavChunk(const float* stereo_chunk, uint32_t dst_frame, uint32_t count, bool overlay, uint32_t existing_len);

    /**
     * @brief Завершує облік файлової операції та звільняє її блокування.
     *
     * @param io_mutex Захоплений м'ютекс файлової операції.
     */
    void __endLoopIo(SemaphoreHandle_t io_mutex);

    /**
     * @brief Звільняє ресурси після невдалої ініціалізації.
     */
    void __freeResources();

    /**
     * @brief Звільняє примітиви синхронізації та від'єднаний стан DSP.
     *
     * @param dsp Від'єднаний стан DSP або nullptr.
     */
    void __freeResources(DspState* dsp);

    /**
     * @brief Додає команду до черги аудіозадачі.
     *
     * @param type Тип команди.
     * @param id Ідентифікатор ноти або інструмента.
     * @param param Додатковий параметр.
     * @param value Числове значення команди.
     * @return true - Команду додано до черги.
     * @return false - Синтезатор недоступний або черга заповнена.
     */
    bool __pushCmd(uint8_t type, uint8_t id, uint8_t param, float value);

    mutable portMUX_TYPE _state_mux = portMUX_INITIALIZER_UNLOCKED;
    DspState* _dsp{nullptr};
    TaskHandle_t _audio_task{nullptr};
    SemaphoreHandle_t _stop_sem{nullptr};
    SemaphoreHandle_t _loop_mutex{nullptr};
    SemaphoreHandle_t _io_mutex{nullptr};
    uint32_t _sample_rate{0u};
    uint32_t _active_io_count{0u};
    uint32_t _last_tap_ms{0u};
    uint32_t _tap_intervals[4]{0u, 0u, 0u, 0u};
    float _synth_level{1.0f};
    float _pcm8_level{1.0f};
    float _pcm32_level{1.0f};
    int16_t _pcm_8k[640]{};
    int16_t _pcm_32k[2048]{};
    uint16_t _pcm_head{0};
    uint16_t _pcm_tail{0};
    uint16_t _pcm_count{0};
    uint16_t _pcm32_head{0};
    uint16_t _pcm32_tail{0};
    uint16_t _pcm32_count{0};
    uint8_t _tap_count{0u};
    uint8_t _tap_idx{0u};
    bool _is_inited{false};
    bool _stop_requested{false};
  };
}  // namespace pixeler
