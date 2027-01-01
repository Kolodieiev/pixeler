/**
 * @file LoRaAdapterFactory.h
 * @brief Фабрика створення адаптера LoRa за макросом збірки.
 */
#pragma once

#include "ILoRaAdapter.h"

class LoRaAdapterFactory
{
public:
  /**
   * @brief Створює екземпляр адаптера відповідно до обраного макроса LORA_MODULE_*.
   *
   * @return Вказівник на створений адаптер (володіння передається викликачу).
   */
  static ILoRaAdapter* create();
};
