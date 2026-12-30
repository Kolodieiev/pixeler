#include "Pixeler.h"

/**
 * @brief Відкладає автоматичне підтвердження образу під час запуску Arduino.
 *
 * @return Завжди true, щоб залишити підтвердження прошивці.
 */
extern "C" bool verifyRollbackLater()
{
  return true;
}

void setup()
{
  // Запустити виконання Pixeler.
  pixeler::Pixeler::begin(80);
}

void loop()
{
  vTaskDelete(NULL);
}
