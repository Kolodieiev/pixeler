#include "PrefBrightContext.h"

#include "../../WidgetCreator.h"
#include "../PrefSelectContext.h"
#include "manager/SettingsManager.h"

static constexpr uint16_t PREF_BRIGHT_MAX{250};
static constexpr uint16_t PREF_BRIGHT_STEP{10};

PrefBrightContext::PrefBrightContext()
{
  const String bright = SettingsManager::get(STR_PREF_BRIGHT);

  if (bright.isEmpty())
    _old_bright = 100;
  else
    _old_bright = atoi(bright.c_str());

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);
  //
  layout->addWidget(WidgetCreator::getWindowHeader(ID_HEADER, STR_BRIGHT));
  //
  _progress = new ProgressBar(ID_PROGRESSBAR);
  layout->addWidget(_progress);
  _progress->setBackColor(THEME_PROGRESS_BACK);
  _progress->setProgressColor(THEME_PROGRESS_FILL);
  _progress->setBorderColor(THEME_PROGRESS_BORDER);
  _progress->setMax(PREF_BRIGHT_MAX);
  _progress->setWidth(UI_WIDTH - 5 * 8);
  _progress->setHeight(20);
  _progress->setProgress(_old_bright);
  _progress->setPos((UI_WIDTH - _progress->getWidth()) / 2, 40);
}

bool PrefBrightContext::loop()
{
  return true;
}

void PrefBrightContext::update()
{
  if (_input.isReleased(BtnID::BTN_OK))
  {
    if (!SettingsManager::set(STR_PREF_BRIGHT, String(_progress->getProgress())))
    {
      showToast(STR_FAIL);
      return;
    }

    openContext(new PrefSelectContext());
  }
  else if (_input.isReleased(BtnID::BTN_BACK))
  {
    _display.setBrightness(_old_bright);
    openContext(new PrefSelectContext());
  }
  else if (_input.isHolded(BtnID::BTN_UP))
  {
    uint16_t cur_progress = _progress->getProgress();

    if (cur_progress < PREF_BRIGHT_MAX)
    {
      cur_progress += PREF_BRIGHT_STEP;
      _progress->setProgress(cur_progress);
      _display.setBrightness(_progress->getProgress());
    }
  }
  else if (_input.isHolded(BtnID::BTN_DOWN))
  {
    uint16_t cur_progress = _progress->getProgress();
    if (cur_progress > PREF_BRIGHT_STEP * 2)
    {
      cur_progress -= PREF_BRIGHT_STEP;
      _progress->setProgress(cur_progress);
      _display.setBrightness(_progress->getProgress());
    }
  }
}
