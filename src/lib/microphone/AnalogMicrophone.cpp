#include "AnalogMicrophone.h"

#if !defined(CONFIG_IDF_TARGET_ESP32P4)
#include "manager/WiFiManager.h"
#endif

static constexpr uint32_t ADC_DMA_BUFFER_FACTOR{2u};
static constexpr uint32_t ADC_CONV_FRAME_SIZE{256u};
#if defined(CONFIG_IDF_TARGET_ESP32S31)
static constexpr uint32_t ADC_PARSE_CHUNK_SAMPLES{32u};
#endif

namespace pixeler
{
  AnalogMicrophone::~AnalogMicrophone()
  {
    deinit();
  }

  bool AnalogMicrophone::init(adc_unit_t adc_unit, adc_channel_t adc_chann, int16_t* out_samps_buff, uint32_t buff_size, uint32_t sample_rate)
  {
    if (_is_inited)
      return true;

    if (!out_samps_buff || buff_size == 0)
    {
      log_e("Недійсний вихідний буфер або розмір буфера");
      esp_restart();
    }

#if !defined(CONFIG_IDF_TARGET_ESP32P4)
    if (adc_unit == ADC_UNIT_2 && _wifi.isEnabled())
    {
      log_e("ADC_UNIT_2 не може працювати одночасно з WiFi");
      return false;
    }
#endif

    _samps_buff = out_samps_buff;
    _buff_size = buff_size;
    _frame_index = 0;

    const uint32_t min_dma_size = ADC_CONV_FRAME_SIZE * ADC_DMA_BUFFER_FACTOR;
    _dma_buffer_actual_size = _buff_size * SOC_ADC_DIGI_RESULT_BYTES * ADC_DMA_BUFFER_FACTOR;
    if (_dma_buffer_actual_size < min_dma_size)
      _dma_buffer_actual_size = min_dma_size;

    _dma_read_buffer = static_cast<uint8_t*>(heap_caps_malloc(_dma_buffer_actual_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!_dma_read_buffer)
    {
      log_e("Не вдалося виділити DMA буфер");
      return false;
    }

    //

    adc_continuous_handle_cfg_t adc_config = {
        .max_store_buf_size = _dma_buffer_actual_size,
        .conv_frame_size = ADC_CONV_FRAME_SIZE,
    };

    if (adc_continuous_new_handle(&adc_config, &_adc_handle) != ESP_OK)
    {
      log_e("Не вдалося створити хендл ADC continuous");
      deinit();
      return false;
    }

    //

    adc_digi_pattern_config_t pattern_config[] = {
        {
#if SOC_ADC_ATTEN_NUM <= 1
            .atten = ADC_ATTEN_DB_0,
#else
            .atten = ADC_ATTEN_DB_12,
#endif
            .channel = adc_chann,
            .unit = adc_unit,
            .bit_width = SOC_ADC_DIGI_MAX_BITWIDTH,
        },
    };

    adc_continuous_config_t dig_cfg = {
        .pattern_num = sizeof(pattern_config) / sizeof(pattern_config[0]),
        .adc_pattern = pattern_config,
        .sample_freq_hz = sample_rate,
        .conv_mode = (adc_unit == ADC_UNIT_1) ? ADC_CONV_SINGLE_UNIT_1 : ADC_CONV_SINGLE_UNIT_2,
#if defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32S2)
        .format = ADC_DIGI_OUTPUT_FORMAT_TYPE1,
#else
        .format = ADC_DIGI_OUTPUT_FORMAT_TYPE2,
#endif
    };

    if (adc_continuous_config(_adc_handle, &dig_cfg) != ESP_OK)
    {
      log_e("Не вдалося налаштувати ADC continuous");
      deinit();
      return false;
    }

#if defined(CONFIG_IDF_TARGET_ESP32S31)
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    const adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = adc_unit,
        .chan = adc_chann,
        .atten = ADC_ATTEN_DB_0,
        .bitwidth = static_cast<adc_bitwidth_t>(SOC_ADC_DIGI_MAX_BITWIDTH),
    };
    const esp_err_t cali_ret = adc_cali_create_scheme_curve_fitting(&cali_cfg, &_cali_handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    const adc_cali_line_fitting_config_t cali_cfg = {
        .unit_id = adc_unit,
        .atten = ADC_ATTEN_DB_0,
        .bitwidth = static_cast<adc_bitwidth_t>(SOC_ADC_DIGI_MAX_BITWIDTH),
    };
    const esp_err_t cali_ret = adc_cali_create_scheme_line_fitting(&cali_cfg, &_cali_handle);
#else
    const esp_err_t cali_ret = ESP_ERR_NOT_SUPPORTED;
#endif
    if (cali_ret != ESP_OK)
    {
      _cali_handle = nullptr;
      log_e("Не вдалося ініціалізувати калібрування ADC: %s", esp_err_to_name(cali_ret));
      deinit();
      return false;
    }
#endif

    //

    adc_continuous_evt_cbs_t cbs = {
        .on_conv_done = convDoneCb,
        .on_pool_ovf = nullptr,
    };

    if (adc_continuous_register_event_callbacks(_adc_handle, &cbs, this) != ESP_OK)
    {
      log_e("Не вдалося зареєструвати колбеки подій ADC");
      deinit();
      return false;
    }

    //

    if (xTaskCreate(readAnalogMicroTask, "AnalogMicroTask", 4096, this, 5, &_read_task_handle) != pdPASS)
    {
      _read_task_handle = nullptr;
      log_e("Не вдалося створити задачу зчитування мікрофона");
      deinit();
      return false;
    }

    //

    if (adc_continuous_start(_adc_handle) != ESP_OK)
    {
      log_e("Не вдалося запустити ADC continuous");
      deinit();
      return false;
    }

    _is_inited = true;
    return true;
  }

  void AnalogMicrophone::deinit()
  {
#if defined(CONFIG_IDF_TARGET_ESP32S31)
    if (!_is_inited && !_adc_handle && !_cali_handle && !_read_task_handle && !_dma_read_buffer)
      return;
#else
    if (!_is_inited && !_adc_handle && !_read_task_handle && !_dma_read_buffer)
      return;
#endif

    if (_adc_handle && _is_inited)
      adc_continuous_stop(_adc_handle);

    if (_read_task_handle)
    {
      TaskHandle_t task_to_delete = _read_task_handle;
      _read_task_handle = nullptr;
      vTaskDelete(task_to_delete);
    }

    if (_adc_handle)
    {
      adc_continuous_deinit(_adc_handle);
      _adc_handle = nullptr;
    }

#if defined(CONFIG_IDF_TARGET_ESP32S31)
    if (_cali_handle)
    {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
      adc_cali_delete_scheme_curve_fitting(_cali_handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
      adc_cali_delete_scheme_line_fitting(_cali_handle);
#endif
      _cali_handle = nullptr;
    }
#endif

    if (_dma_read_buffer)
    {
      heap_caps_free(_dma_read_buffer);
      _dma_read_buffer = nullptr;
      _dma_buffer_actual_size = 0;
    }

    _is_inited = false;
    _frame_index = 0;
    log_i("AnalogMicrophone деініціалізовано");
  }

  bool AnalogMicrophone::isDataFull() const
  {
    return _frame_index >= _buff_size;
  }

  void AnalogMicrophone::resetFrameIndex()
  {
    _frame_index = 0;
  }

  void AnalogMicrophone::setGain(uint8_t gain)
  {
    _gain = gain;
  }

  bool AnalogMicrophone::convDoneCb(adc_continuous_handle_t handle, const adc_continuous_evt_data_t* edata, void* user_data)
  {
    BaseType_t ret_task_woken = pdFALSE;
    AnalogMicrophone* self = static_cast<AnalogMicrophone*>(user_data);

    if (self)
    {
      TaskHandle_t task_handle = self->_read_task_handle;
      if (task_handle)
        vTaskNotifyGiveFromISR(task_handle, &ret_task_woken);
    }

    return (ret_task_woken == pdTRUE);
  }

  void AnalogMicrophone::readAnalogMicroTask(void* arg)
  {
    AnalogMicrophone* self = static_cast<AnalogMicrophone*>(arg);
    if (!self || !self->_adc_handle || !self->_dma_read_buffer)
    {
      log_e("Недійсний аргумент або неініціалізований ADC/DMA буфер");
      esp_restart();
    }

    uint32_t bytes_read;
    esp_err_t ret;

    while (1)
    {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

      ret = adc_continuous_read(self->_adc_handle, self->_dma_read_buffer, self->_dma_buffer_actual_size, &bytes_read, 0);

      if (ret == ESP_OK)
      {
        const int32_t gain = self->_gain;

#if defined(CONFIG_IDF_TARGET_ESP32S31)
        adc_continuous_data_t parsed[ADC_PARSE_CHUNK_SAMPLES];
        constexpr uint32_t CHUNK_BYTES = ADC_PARSE_CHUNK_SAMPLES * SOC_ADC_DIGI_RESULT_BYTES;

        for (uint32_t offset = 0; offset < bytes_read && self->_frame_index < self->_buff_size; offset += CHUNK_BYTES)
        {
          const uint32_t remaining = bytes_read - offset;
          const uint32_t chunk_len = remaining < CHUNK_BYTES ? remaining : CHUNK_BYTES;
          uint32_t parsed_num = 0;

          if (adc_continuous_parse_data(self->_adc_handle, &self->_dma_read_buffer[offset], chunk_len, parsed, &parsed_num) != ESP_OK)
            continue;

          for (uint32_t j = 0; j < parsed_num; ++j)
          {
            const uint32_t frame_index = self->_frame_index;
            if (frame_index >= self->_buff_size)
              break;

            if (!parsed[j].valid)
              continue;

            int voltage_mv = 0;
            if (adc_cali_chan_raw_to_voltage(self->_cali_handle, parsed[j].channel, static_cast<int>(parsed[j].raw_data), &voltage_mv) != ESP_OK)
              continue;

            int32_t sample = static_cast<int32_t>(voltage_mv) * gain;
            if (sample > INT16_MAX)
              sample = INT16_MAX;
            else if (sample < INT16_MIN)
              sample = INT16_MIN;

            self->_samps_buff[frame_index] = static_cast<int16_t>(sample);
            self->_frame_index = frame_index + 1;
          }
        }
#else
        for (uint32_t i = 0; i < bytes_read; i += SOC_ADC_DIGI_RESULT_BYTES)
        {
          const uint32_t frame_index = self->_frame_index;
          if (frame_index >= self->_buff_size)
            break;

          const adc_digi_output_data_t* p = reinterpret_cast<const adc_digi_output_data_t*>(&self->_dma_read_buffer[i]);

#if defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32S2)
          const uint16_t adc_raw = p->type1.data;
#else
          const uint16_t adc_raw = p->type2.data;
#endif
          int32_t sample = (static_cast<int32_t>(adc_raw) - 2048) * gain;
          if (sample > INT16_MAX)
            sample = INT16_MAX;
          else if (sample < INT16_MIN)
            sample = INT16_MIN;

          self->_samps_buff[frame_index] = static_cast<int16_t>(sample);
          self->_frame_index = frame_index + 1;
        }
#endif
      }
      else if (ret != ESP_ERR_TIMEOUT)
      {
        log_e("Не вдалося зчитати дані АЦП: %s", esp_err_to_name(ret));
      }
    }
  }
}  // namespace pixeler
