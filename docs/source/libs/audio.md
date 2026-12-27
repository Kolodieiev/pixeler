### Аудіо (`audio/`)

Каталог `src/lib/audio/` об'єднує компоненти для декодування, фільтрації та відтворення звуку:

* `Audio.h`, `AudioWorker.h` — аудіоплеєр із фоновою задачею відтворення, еквалайзером, локальними файлами, плейлистами, вебпотоками та збиранням 16-смугового спектра (`Audio::setSpectrumEnabled()`, `Audio::getSpectrum()`).
* `decoder/mp3/`, `decoder/aac/`, `decoder/flac/` — вбудовані декодери MP3, AAC та FLAC.
* `decoder/amr/AmrDecoder.h` — декодер AMR-NB.
* `decoder/wav/WavDecoder.h` — парсер і декодер WAV (PCM 8/16/24/32-біт і float 32-біт) у нормалізовані семпли `[-1, 1]`.
* `filter/filter.h` — аудіофільтри.

Суміжні аудіобібліотеки винесені в окремі розділи:
* [Візуалізатор спектра (`visualizer/`)](visualizer.md) — `SpectrumVisualizer` для відображення 16-смугового спектра на дисплеї та стрічках NeoPixel.
* [Аналоговий мікрофон (`microphone/`)](microphone.md) — `AnalogMicrophone` для захоплення аудіо через `adc_continuous` та DMA.
