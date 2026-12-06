#include "HomeContext.h"

#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr uint8_t PIN_CAM_PWR = 32u;  // LOW - enable
static constexpr uint8_t PIN_LED_PWR = 33u;  // HIGH - enable

HomeContext::HomeContext()
{
  setCpuFrequency(FREQ_MAX);

  log_i("Старт");

  // initPins();

  // if (_fs.mount())
  //   log_i("Карту пам'яті примонтовано");
  // else
  //   log_e("Помилка монтування карти пам'яті");

  // if (psramInit())
  //   log_i("PSRAM успішно ініціалізовано");
  // else
  //   log_e("Помилка ініціалізції PSRAM");

  // digitalWrite(PIN_LED_PWR, HIGH);
}

HomeContext::~HomeContext()
{
}

bool HomeContext::loop()
{
  return true;
}

void HomeContext::update()
{
}

void HomeContext::initPins()
{
  pinMode(PIN_CAM_PWR, OUTPUT);
  pinMode(PIN_LED_PWR, OUTPUT);
}
