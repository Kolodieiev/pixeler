#include "KeyboardRow.h"

#include "../text/Label.h"

namespace pixeler
{
  KeyboardRow::KeyboardRow(uint16_t widget_ID) : IWidgetContainer(widget_ID, TYPE_KB_ROW) {}

  void KeyboardRow::copyTo(IWidget* widget) const
  {
    IWidgetContainer::copyTo(widget);

    KeyboardRow* clone = static_cast<KeyboardRow*>(widget);
    clone->_cur_focus_pos = _cur_focus_pos;
    clone->_btn_height = _btn_height;
    clone->_btns_spacing = _btns_spacing;
  }

  KeyboardRow* KeyboardRow::clone(uint16_t id) const
  {
    try
    {
      KeyboardRow* clone = new KeyboardRow(id);
      copyTo(clone);
      return clone;
    }
    catch (const std::bad_alloc& e)
    {
      log_e("%s", e.what());
      esp_restart();
    }
  }

  uint16_t KeyboardRow::getCurrBtnID() const
  {
    return getFocusBtn()->getID();
  }

  String KeyboardRow::getCurrBtnTxt() const
  {
    return getFocusBtn()->castTo<Label>()->getText();
  }

  bool KeyboardRow::focusUp()
  {
    if (_widgets.empty() || _cur_focus_pos == 0)
      return false;

    getFocusBtn()->removeFocus();
    --_cur_focus_pos;
    getFocusBtn()->setFocus();

    return true;
  }

  bool KeyboardRow::focusDown()
  {
    const size_t total = _widgets.size();
    if (total == 0 || _cur_focus_pos >= total - 1)
      return false;

    getFocusBtn()->removeFocus();
    ++_cur_focus_pos;
    getFocusBtn()->setFocus();

    return true;
  }

  void KeyboardRow::setBtnHeight(uint16_t height)
  {
    _btn_height = height > 0 ? height : 1;
    _is_changed = true;
  }

  uint16_t KeyboardRow::getBtnsHeight() const
  {
    return _btn_height;
  }

  void KeyboardRow::setBtnsSpacing(uint16_t spacing)
  {
    _btns_spacing = spacing > 0 ? spacing : 1;
    _is_changed = true;
  }

  uint16_t KeyboardRow::getBtnsSpacing() const
  {
    return _btns_spacing;
  }

  uint16_t KeyboardRow::getCurFocusPos() const
  {
    return _cur_focus_pos;
  }

  void KeyboardRow::setFocus(uint16_t pos)
  {
    const size_t total = _widgets.size();
    if (total == 0)
      return;

    getFocusBtn()->removeFocus();

    _cur_focus_pos = (pos >= total) ? (total - 1) : pos;

    getFocusBtn()->setFocus();
  }

  void KeyboardRow::removeFocus()
  {
    if (_widgets.empty())
      return;

    getFocusBtn()->removeFocus();
    _cur_focus_pos = 0;
  }

  IWidget* KeyboardRow::getFocusBtn() const
  {
    const size_t total = _widgets.size();
    if (total == 0)
    {
      log_e("Не додано жодної кнопки");
      esp_restart();
    }

    if (_cur_focus_pos >= total)
    {
      log_e("Некоректна позиція фокусу");
      esp_restart();
    }

    IWidget* item = _widgets[_cur_focus_pos];
    if (!item)
    {
      log_e("Кнопку не знайдено");
      esp_restart();
    }

    return item;
  }

  void KeyboardRow::onDraw()
  {
    const size_t total = _widgets.size();

    if (!_is_changed && _layout_fits)
    {
      for (const IWidget* widget : _widgets)
      {
        if (widget->isChanged())
        {
          _is_changed = true;
          break;
        }
      }
    }

    if (!_is_changed && !_layout_fits)
    {
      for (IWidget* widget : _widgets)
      {
        if (static_cast<uint32_t>(widget->castTo<Label>()->getCharHgt()) + 4 > _height)
        {
          _is_changed = true;
          break;
        }
      }
    }

    if (!_is_changed)
    {
      if (_visibility != INVISIBLE && _is_enabled)
      {
        for (size_t i{0}; i < total; ++i)
          if (_widgets[i]->getWidth() > 0)
            _widgets[i]->onDraw();
      }
      return;
    }

    _is_changed = false;

    if (_visibility == INVISIBLE)
    {
      hide();
      return;
    }

    if (total == 0)
    {
      clear();
      return;
    }

    uint32_t btn_height = _btn_height;
    std::vector<uint32_t> widths;
    try
    {
      widths.reserve(total);
      for (IWidget* widget : _widgets)
      {
        Label* label = widget->castTo<Label>();
        widths.push_back(static_cast<uint32_t>(label->getTextWidth()) + 4);
        const uint32_t min_height = static_cast<uint32_t>(label->getCharHgt()) + 4;
        if (btn_height < min_height)
          btn_height = min_height;
      }
    }
    catch (const std::bad_alloc& e)
    {
      log_e("%s", e.what());
      esp_restart();
    }

    if (btn_height > UINT16_MAX)
    {
      clear();
      log_e("Висота кнопки клавіатури перевищує допустиму");
      _layout_fits = false;
      for (IWidget* widget : _widgets)
        widget->setWidth(0);
      return;
    }

    if (_height < btn_height)
      _height = btn_height;

    clear();

    const uint16_t y = (_height - btn_height) / 2;
    const size_t num_gaps = total + 1;
    if (total > _width || num_gaps > _width - total)
    {
      log_e("Недостатньо місця для кнопок клавіатури");
      _layout_fits = false;
      for (IWidget* widget : _widgets)
        widget->setWidth(0);
      return;
    }

    _layout_fits = true;
    const uint32_t max_btn_space = _width - num_gaps;
    uint32_t min_width_sum{0};
    for (const uint32_t width : widths)
      min_width_sum += width;

    bool reduced_width{false};
    if (min_width_sum > max_btn_space)
    {
      reduced_width = true;
      min_width_sum = 0;
      for (uint32_t& width : widths)
      {
        width -= 2;
        min_width_sum += width;
      }
    }

    if (min_width_sum > max_btn_space)
    {
      min_width_sum = total;
      for (uint32_t& width : widths)
        width = 1;
    }

    const uint16_t spacing = reduced_width ? 1 : min_width_sum + static_cast<uint32_t>(_btns_spacing) * num_gaps <= _width ? _btns_spacing :
                                                                                                                             (_width - min_width_sum) / num_gaps;
    const uint32_t available_width = _width - spacing * num_gaps;

    uint32_t low{1};
    uint32_t high = available_width / total;
    while (low < high)
    {
      const uint32_t mid = low + (high - low + 1) / 2;
      uint32_t sum{0};
      for (const uint32_t width : widths)
      {
        const uint32_t candidate = width > mid ? width : mid;
        if (candidate > available_width - sum)
        {
          sum = available_width + 1;
          break;
        }
        sum += candidate;
      }

      if (sum <= available_width)
        low = mid;
      else
        high = mid - 1;
    }

    uint32_t used_width{0};
    for (uint32_t& width : widths)
    {
      if (width < low)
        width = low;
      used_width += width;
    }

    uint32_t extra_pixels = available_width - used_width;
    uint32_t x = spacing;
    for (size_t i{0}; i < total; ++i)
    {
      uint32_t width = widths[i];
      if (width == low && extra_pixels > 0)
      {
        ++width;
        --extra_pixels;
      }

      _widgets[i]->setPos(x, y);
      _widgets[i]->setWidth(width);
      _widgets[i]->setHeight(btn_height);
      _widgets[i]->onDraw();
      x += width + spacing;
    }
  }
}  // namespace pixeler
