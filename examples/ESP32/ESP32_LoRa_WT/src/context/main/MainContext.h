#pragma once

#include "context/IContext.h"
#include "manager/res/BmpLoader.h"
#include "widget/text/Label.h"

using namespace pixeler;

class MainContext : public IContext
{
public:
  MainContext();
  virtual ~MainContext();

protected:
  virtual bool loop() override;
  virtual void update() override;

  private:

};
