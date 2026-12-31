#include "MainContext.h"

MainContext::MainContext()
{
  setCpuFrequency(FREQ_MAX);
  
  
}

MainContext::~MainContext()
{

}

bool MainContext::loop()
{
  return true;
}

void MainContext::update()
{

}
