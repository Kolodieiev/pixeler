/**
 * @file LRE32.h
 * @brief Драйвер UART-модуля LoRa сімейства Ebyte E32-433T (SX1278, 410-441 МГц)
 */
#pragma once

#include "ILoRaUart.h"

namespace pixeler
{
  class LRE32 final : public ILoRaUart
  {
  public:
    /**
     * @brief Створює екземпляр драйвера E32-433T.
     *
     * @param pins Конфігурація UART та пінів M0, M1, AUX.
     */
    explicit LRE32(const UartPinConfig& pins);

    ~LRE32() override = default;

    /**
     * @brief Вмикає або вимикає корекцію помилок FEC на рівні модуля.
     * Вимкнення FEC зменшує затримку, увімкнення підвищує стійкість до завад.
     * Для застосування викличте applySettings().
     *
     * @param enabled true - FEC увімкнено (за замовчуванням), false - вимкнено.
     */
    void setFecEnabled(bool enabled);

    /**
     * @brief Повертає стан налаштування FEC.
     *
     * @return true - Якщо FEC увімкнено.
     * @return false - Інакше.
     */
    bool isFecEnabled() const;

  protected:
    void configShadowReg() final override;
    bool writeRegisters(bool save_to_flash) final override;
    bool readRegisters() final override;

  private:
    uint8_t _shadow_regs[6]{};
    bool _fec_enabled{true};
  };
}  // namespace pixeler
