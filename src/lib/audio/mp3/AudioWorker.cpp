#include "AudioWorker.h"

#include <cstring>

static constexpr uint32_t AUDIO_TASK_STACK_SIZE = 40u * 1024u;
static constexpr UBaseType_t AUDIO_TASK_PRIORITY = 12u;
static constexpr uint32_t SPECTRUM_UPDATE_INTERVAL = 25u;

AudioWorker::~AudioWorker()
{
  if (_task)
  {
    Command command{SHUTDOWN};
    if (!sendCommand(command))
    {
      log_e("Не вдалося зупинити аудіозадачу");
      esp_restart();
    }
  }
  if (_commands)
    vQueueDelete(_commands);
  if (_command_done)
    vSemaphoreDelete(_command_done);
  if (_command_lock)
    vSemaphoreDelete(_command_lock);
}

bool AudioWorker::begin(BaseType_t core)
{
  if (_task)
    return true;

  _commands = xQueueCreate(1, sizeof(Command*));
  _command_done = xSemaphoreCreateBinary();
  _command_lock = xSemaphoreCreateMutex();
  if (!_commands || !_command_done || !_command_lock)
    return false;

  if (xTaskCreatePinnedToCore(taskEntry, "mp3_audio", AUDIO_TASK_STACK_SIZE, this,
                              AUDIO_TASK_PRIORITY, &_task, core) != pdPASS)
  {
    _task = nullptr;
    return false;
  }
  Command command{INIT};
  return sendCommand(command) && command.result;
}

bool AudioWorker::sendCommand(Command& command)
{
  if (!_task)
    return false;

  if (xSemaphoreTake(_command_lock, portMAX_DELAY) != pdTRUE)
    return false;

  Command* pending = &command;
  if (xQueueSend(_commands, &pending, portMAX_DELAY) != pdTRUE)
  {
    xSemaphoreGive(_command_lock);
    log_e("Не вдалося виконати аудіокоманду");
    return false;
  }
  while (xSemaphoreTake(_command_done, portMAX_DELAY) != pdTRUE)
    delay(1);

  xSemaphoreGive(_command_lock);
  return true;
}

void AudioWorker::updateSnapshot()
{
  const bool running = _audio.isRunning();
  const bool new_stream_title = _audio.hasNewStreamTitle();
  const uint32_t duration = _audio.getAudioFileDuration();
  const uint32_t time = _audio.getAudioCurrentTime();
  const uint8_t max_volume = _audio.maxVolume();
  portENTER_CRITICAL(&_snapshot_lock);
  _running = running;
  _new_stream_title = new_stream_title;
  _duration = duration;
  _time = time;
  _max_volume = max_volume;
  portEXIT_CRITICAL(&_snapshot_lock);
}

void AudioWorker::taskEntry(void* argument)
{
  AudioWorker* self = static_cast<AudioWorker*>(argument);
  uint32_t spectrum_time = 0;
  uint8_t cycles = 0;
  while (true)
  {
    Command* command = nullptr;
    if (xQueueReceive(self->_commands, &command, 0) == pdTRUE)
    {
      const bool shutdown = command->type == SHUTDOWN;
      switch (command->type)
      {
        case INIT:
          command->result = self->_audio.begin();
          break;
        case CONNECT_HOST:
          command->result = self->_audio.connecttohost(command->text);
          break;
        case CONNECT_FILE:
          command->result = self->_audio.connecttoFS(command->text);
          break;
        case PAUSE_RESUME:
          command->result = self->_audio.pauseResume();
          break;
        case STOP:
          command->result = self->_audio.stopSong();
          break;
        case SEEK_POSITION:
          command->result = self->_audio.setAudioPlayPosition(command->value);
          break;
        case SEEK_OFFSET:
          command->result = self->_audio.setTimeOffset(command->value);
          break;
        case SET_VOLUME:
          self->_audio.setVolume(command->value);
          break;
        case SET_VOLUME_STEPS:
          self->_audio.setVolumeSteps(command->value);
          break;
        case SET_MONO:
          self->_audio.forceMono(command->value);
          break;
        case SET_EQUALIZER_ENABLED:
          self->_audio.setEqualizerEnabled(command->value);
          break;
        case SET_EQUALIZER:
          command->result = self->_audio.setEqualizer(command->values[0], command->values[1], command->values[2]);
          break;
        case GET_STREAM_TITLE:
          command->result_text = self->_audio.getStreamTitle();
          break;
        case RESET_STREAM_TITLE:
          self->_audio.resetStreamTitleState();
          break;
        case SHUTDOWN:
          self->_audio.stopSong();
          break;
      }
      self->updateSnapshot();
      if (xSemaphoreGive(self->_command_done) != pdTRUE)
      {
        log_e("Не вдалося завершити аудіокоманду");
        esp_restart();
      }
      if (shutdown)
        break;
    }

    portENTER_CRITICAL(&self->_snapshot_lock);
    const bool spectrum_requested = self->_spectrum_requested;
    const uint32_t spectrum_generation = self->_spectrum_generation;
    const float gain = self->_spectrum_gain;
    const float high = self->_spectrum_high;
    const float low = self->_spectrum_low;
    const float mid = self->_spectrum_mid;
    portEXIT_CRITICAL(&self->_snapshot_lock);

    self->_audio.setSpectrumEnabled(spectrum_requested);
    self->_audio.loop();
    self->updateSnapshot();

    if (spectrum_requested && millis() - spectrum_time >= SPECTRUM_UPDATE_INTERVAL)
    {
      spectrum_time = millis();
      uint8_t bands[16]{};
      const bool valid = self->_audio.getSpectrum(bands, gain, high, low, mid);
      portENTER_CRITICAL(&self->_snapshot_lock);
      if (self->_spectrum_requested && self->_spectrum_generation == spectrum_generation)
      {
        memcpy(self->_spectrum, bands, sizeof(bands));
        self->_spectrum_valid = valid;
      }
      portEXIT_CRITICAL(&self->_snapshot_lock);
    }
    if (!self->_audio.isRunning() || ++cycles >= 32)
    {
      cycles = 0;
      delay(1);
    }
  }
  vTaskDelete(nullptr);
}

bool AudioWorker::connecttohost(const char* host)
{
  Command command{CONNECT_HOST};
  command.text = host;
  return sendCommand(command) && command.result;
}

bool AudioWorker::connecttoFS(const char* path)
{
  Command command{CONNECT_FILE};
  command.text = path;
  return sendCommand(command) && command.result;
}

bool AudioWorker::pauseResume()
{
  Command command{PAUSE_RESUME};
  return sendCommand(command) && command.result;
}

uint32_t AudioWorker::stopSong()
{
  Command command{STOP};
  return sendCommand(command) ? command.result : 0;
}

bool AudioWorker::setAudioPlayPosition(uint16_t seconds)
{
  Command command{SEEK_POSITION};
  command.value = seconds;
  return sendCommand(command) && command.result;
}

bool AudioWorker::setTimeOffset(int seconds)
{
  Command command{SEEK_OFFSET};
  command.value = seconds;
  return sendCommand(command) && command.result;
}

void AudioWorker::setVolume(uint8_t volume)
{
  Command command{SET_VOLUME};
  command.value = volume;
  sendCommand(command);
}

void AudioWorker::setVolumeSteps(uint8_t steps)
{
  Command command{SET_VOLUME_STEPS};
  command.value = steps;
  sendCommand(command);
}

void AudioWorker::forceMono(bool enabled)
{
  Command command{SET_MONO};
  command.value = enabled;
  sendCommand(command);
}

void AudioWorker::setEqualizerEnabled(bool enabled)
{
  Command command{SET_EQUALIZER_ENABLED};
  command.value = enabled;
  sendCommand(command);
}

bool AudioWorker::setEqualizer(float low, float mid, float high)
{
  Command command{SET_EQUALIZER};
  command.values[0] = low;
  command.values[1] = mid;
  command.values[2] = high;
  return sendCommand(command) && command.result;
}

uint8_t AudioWorker::maxVolume()
{
  portENTER_CRITICAL(&_snapshot_lock);
  const uint8_t volume = _max_volume;
  portEXIT_CRITICAL(&_snapshot_lock);
  return volume;
}

bool AudioWorker::isRunning()
{
  portENTER_CRITICAL(&_snapshot_lock);
  const bool running = _running;
  portEXIT_CRITICAL(&_snapshot_lock);
  return running;
}

uint32_t AudioWorker::getAudioFileDuration()
{
  portENTER_CRITICAL(&_snapshot_lock);
  const uint32_t duration = _duration;
  portEXIT_CRITICAL(&_snapshot_lock);
  return duration;
}

uint32_t AudioWorker::getAudioCurrentTime()
{
  portENTER_CRITICAL(&_snapshot_lock);
  const uint32_t time = _time;
  portEXIT_CRITICAL(&_snapshot_lock);
  return time;
}

bool AudioWorker::hasNewStreamTitle()
{
  portENTER_CRITICAL(&_snapshot_lock);
  const bool updated = _new_stream_title;
  portEXIT_CRITICAL(&_snapshot_lock);
  return updated;
}

String AudioWorker::getStreamTitle()
{
  Command command{GET_STREAM_TITLE};
  if (!sendCommand(command))
    return String();

  return command.result_text;
}

void AudioWorker::resetStreamTitleState()
{
  Command command{RESET_STREAM_TITLE};
  sendCommand(command);
}

void AudioWorker::setSpectrumEnabled(bool enabled)
{
  portENTER_CRITICAL(&_snapshot_lock);
  if (_spectrum_requested != enabled)
  {
    _spectrum_requested = enabled;
    ++_spectrum_generation;
    _spectrum_valid = false;
    memset(_spectrum, 0, sizeof(_spectrum));
  }
  portEXIT_CRITICAL(&_snapshot_lock);
}

bool AudioWorker::getSpectrum(uint8_t* bands, float gain, float high_gain, float low_gain, float mid_gain)
{
  portENTER_CRITICAL(&_snapshot_lock);
  _spectrum_gain = gain;
  _spectrum_high = high_gain;
  _spectrum_low = low_gain;
  _spectrum_mid = mid_gain;
  memcpy(bands, _spectrum, sizeof(_spectrum));
  const bool valid = _spectrum_valid;
  portEXIT_CRITICAL(&_snapshot_lock);
  return valid;
}
