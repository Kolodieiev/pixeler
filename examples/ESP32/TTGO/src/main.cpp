#include "Pixeler.h"

void setup()
{
  // Запустити виконання Pixeler.
  pixeler::Pixeler::begin(80);
}

void loop()
{
  vTaskDelete(NULL);
}
