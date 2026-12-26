#pragma once

#include "defines.h"

namespace pixeler
{
  class SFX
  {
  public:
    SFX(const uint8_t* data_buf, uint32_t data_size);

    void play();
    void stop();
    int16_t getNextSample();

    void setOnRepeat(bool repeat);
    bool isPlaying() const;

    void setVolume(uint8_t volume);
    uint8_t getVolume() const;

    /**
     * @brief Встановлює стереопанораму доріжки (-100 = лівий канал, 0 = центр, +100 = правий канал).
     *
     * @param pan Значення панорами в діапазоні [-100..100].
     */
    void setPan(int8_t pan);

    /**
     * @brief Повертає множник лівого каналу [0..256] для мікшера.
     *
     * @return uint16_t Множник лівого каналу.
     */
    uint16_t getLeftPanScale() const;

    /**
     * @brief Повертає множник правого каналу [0..256] для мікшера.
     *
     * @return uint16_t Множник правого каналу.
     */
    uint16_t getRightPanScale() const;

    // Встановити коефіцієнт фільтрації шуму. По замовчуванню встановлено 1 (без фільтрації).
    void setFiltrationLvl(uint16_t lvl);

    SFX* clone() const;

  private:
    SFX() : _data_buf{nullptr}, _data_size{0} {}
    void updateThreshold();

  private:
    const uint8_t* _data_buf{nullptr};
    const uint32_t _data_size;
    uint32_t _current_sample{0};

    uint16_t _filtration_lvl{1};
    uint16_t _cached_threshold{0};
    uint16_t _volume_scale{128};  // Поточний згладжений масштаб гучності 0..256
    uint16_t _target_volume_scale{128};
    uint16_t _pan_left_scale{256};
    uint16_t _target_pan_left_scale{256};
    uint16_t _pan_right_scale{256};
    uint16_t _target_pan_right_scale{256};
    uint8_t _volume_percent{50};  // Гучність у відсотках (0..100)
    int8_t _pan{0};               // Панорама -100..+100 (0 = центр)
    bool _is_playing{true};
    bool _on_repeat{false};
  };
}  // namespace pixeler
