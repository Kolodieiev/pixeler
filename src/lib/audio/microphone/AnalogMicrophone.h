#pragma once
#include <esp_adc/adc_continuous.h>
#if defined(CONFIG_IDF_TARGET_ESP32S31)
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#endif

#include "defines.h"

namespace pixeler
{
  class AnalogMicrophone
  {
  public:
    AnalogMicrophone() = default;
    ~AnalogMicrophone();

    AnalogMicrophone(const AnalogMicrophone&) = delete;
    AnalogMicrophone& operator=(const AnalogMicrophone&) = delete;
    AnalogMicrophone(AnalogMicrophone&&) = delete;
    AnalogMicrophone& operator=(AnalogMicrophone&&) = delete;

    /**
     * @brief Ініціалізує аналоговий мікрофон.
     *
     * @param adc_unit На рівні esp-idf підтримується тільки UNIT_1
     * @param adc_chann Канал (не пін).
     * @param out_samps_buff Вихідний буфер.
     * @param buff_size Розмір вихідного буфера.
     * @param sample_rate Частота дискретизації.
     * @return true - Якщо ініціалізація відбулась успішно.
     * @return false - Інакше.
     */
    bool init(adc_unit_t adc_unit, adc_channel_t adc_chann, int16_t* out_samps_buff, uint32_t buff_size, uint32_t sample_rate = 16000);

    /**
     * @brief Деініціалізує аналоговий мікрофон, звільняючи ресурси.
     */
    void deinit();

    /**
     * @brief Перевіряє, чи заповнений внутрішній буфер семплів.
     * @return true - якщо буфер заповнений, false - інакше.
     */
    bool isDataFull() const
    {
      return _frame_index >= _buff_size;
    }

    /**
     * @brief Скидає індекс буфера, дозволяючи перезапис.
     */
    void resetFrameIndex()
    {
      _frame_index = 0;
    }

    /**
     * @brief Встановлює коефіцієнт підсилення (для обробки семплів, не впливає на ADC).
     * @param gain Коефіцієнт підсилення.
     */
    void setGainFactor(uint8_t gain)
    {
      _gain = gain;
    }

  private:
    static bool convDoneCb(adc_continuous_handle_t handle, const adc_continuous_evt_data_t* edata, void* user_data);
    static void readAnalogMicroTask(void* arg);

  private:
    TaskHandle_t _read_task_handle{nullptr};
    adc_continuous_handle_t _adc_handle{nullptr};
#if defined(CONFIG_IDF_TARGET_ESP32S31)
    adc_cali_handle_t _cali_handle{nullptr};
#endif

    int16_t* _samps_buff{nullptr};
    uint8_t* _dma_read_buffer{nullptr};

    uint32_t _dma_buffer_actual_size{0};

    volatile uint32_t _frame_index{0};
    uint32_t _buff_size{0};

    volatile uint8_t _gain{1};

    bool _is_inited{false};
  };
}  // namespace pixeler
