#include "LoRaAdapterFactory.h"

#include "config/lora_wt_config.h"

#if defined(LORA_MODULE_E22M)
#include "E22MLoRaAdapter.h"
#elif defined(LORA_MODULE_E220T)
#include "E220TLoRaAdapter.h"
#elif defined(LORA_MODULE_E32)
#include "E32LoRaAdapter.h"
#else
#error "Не обрано тип модуля LoRa: визначте LORA_MODULE_E22M, LORA_MODULE_E220T або LORA_MODULE_E32"
#endif

ILoRaAdapter* LoRaAdapterFactory::create()
{
#if defined(LORA_MODULE_E22M)
  return new E22MLoRaAdapter();
#elif defined(LORA_MODULE_E220T)
  return new E220TLoRaAdapter();
#elif defined(LORA_MODULE_E32)
  return new E32LoRaAdapter();
#endif
}
