/**
 * @file LRE220T.h
 * @brief Драйвер UART-модуля LoRa сімейства Ebyte E220-400T (LLCC68, 410.125-493.125 МГц)
 */
#pragma once

#include "ILoRaUart.h"

namespace pixeler
{
  class LRE220T final : public ILoRaUart
  {
  public:
    /**
     * @brief Створює екземпляр драйвера E220-400T.
     *
     * @param pins Конфігурація UART та пінів M0, M1, AUX.
     */
    explicit LRE220T(const UartPinConfig& pins);

    ~LRE220T() override = default;

    /**
     * @brief Встановлює 16-бітний апаратний ключ шифрування E220T (регістри 0x06-0x07).
     * Для застосування викличте applySettings().
     *
     * @param key Ключ шифрування (0 = стандартний без ключа).
     */
    void setCryptKey(uint16_t key);

    /**
     * @brief Вмикає або вимикає режим Listen-Before-Talk (LBT).
     * Для голосового потоку Codec2 рекомендується залишати вимкненим для мінімального джитеру.
     *
     * @param enabled true - LBT увімкнено, false - вимкнено (за замовчуванням).
     */
    void setLbtEnabled(bool enabled);

  protected:
    void configShadowReg() final override;
    bool writeRegisters(bool save_to_flash) final override;
    bool readRegisters() final override;

  private:
    uint8_t selectSubPacketCode() const;

    uint16_t _crypt_key{0};
    uint8_t _shadow_regs[8]{};
    bool _lbt_enabled{false};
  };
}  // namespace pixeler
