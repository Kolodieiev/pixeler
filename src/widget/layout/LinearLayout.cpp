#include "LinearLayout.h"

namespace pixeler
{
  LinearLayout::LinearLayout(uint16_t widget_ID, TypeID type_ID) : IWidgetContainer(widget_ID, type_ID) {}

  void LinearLayout::setOrientation(Orientation orientation)
  {
    if (_orientation == orientation)
      return;

    _orientation = orientation;
    _is_changed = true;
  }

  IWidget::Orientation LinearLayout::getOrientation() const
  {
    return _orientation;
  }

  void LinearLayout::setSpacing(uint16_t spacing)
  {
    if (_spacing == spacing)
      return;

    _spacing = spacing;
    _is_changed = true;
  }

  uint16_t LinearLayout::getSpacing() const
  {
    return _spacing;
  }

  void LinearLayout::setPadding(uint8_t padding)
  {
    if (_h_padding == padding && _v_padding == padding)
      return;

    _h_padding = padding;
    _v_padding = padding;
    _is_changed = true;
  }

  void LinearLayout::setHPadding(uint8_t h_padding)
  {
    if (_h_padding == h_padding)
      return;

    _h_padding = h_padding;
    _is_changed = true;
  }

  void LinearLayout::setVPadding(uint8_t v_padding)
  {
    if (_v_padding == v_padding)
      return;

    _v_padding = v_padding;
    _is_changed = true;
  }

  void LinearLayout::setMainAlign(Alignment align)
  {
    if (_main_align == align)
      return;

    _main_align = align;
    _is_changed = true;
  }

  IWidget::Alignment LinearLayout::getMainAlign() const
  {
    return _main_align;
  }

  void LinearLayout::setCrossAlign(Alignment align)
  {
    if (_cross_align == align)
      return;

    _cross_align = align;
    _is_changed = true;
  }

  IWidget::Alignment LinearLayout::getCrossAlign() const
  {
    return _cross_align;
  }

  void LinearLayout::setStretchMain(bool state)
  {
    if (_stretch_main == state)
      return;

    _stretch_main = state;
    _is_changed = true;
  }

  bool LinearLayout::isStretchMain() const
  {
    return _stretch_main;
  }

  void LinearLayout::setStretchCross(bool state)
  {
    if (_stretch_cross == state)
      return;

    _stretch_cross = state;
    _is_changed = true;
  }

  bool LinearLayout::isStretchCross() const
  {
    return _stretch_cross;
  }

  void LinearLayout::setSpaceEvenly(bool state)
  {
    if (_space_evenly == state)
      return;

    _space_evenly = state;
    _is_changed = true;
  }

  bool LinearLayout::isSpaceEvenly() const
  {
    return _space_evenly;
  }

  void LinearLayout::updateLayout()
  {
    _is_changed = true;
  }

  void LinearLayout::layoutChildren()
  {
    const uint16_t border_inset = _has_border ? 1 : 0;
    const uint16_t start_x = border_inset + _h_padding;
    const uint16_t start_y = border_inset + _v_padding;

    const uint16_t inner_w = _width > start_x * 2 ? _width - start_x * 2 : 0;
    const uint16_t inner_h = _height > start_y * 2 ? _height - start_y * 2 : 0;

    uint16_t cursor = (_orientation == VERTICAL) ? start_y : start_x;
    const uint16_t avail_main = (_orientation == VERTICAL) ? inner_h : inner_w;

    uint16_t visible_cnt = 0;
    uint32_t total_main = 0;
    if (_stretch_main || _space_evenly || _main_align != ALIGN_START)
    {
      for (const IWidget* widget : _widgets)
      {
        if (widget->getVisibility() == INVISIBLE)
          continue;

        total_main += (_orientation == VERTICAL) ? widget->getHeight() : widget->getWidth();
        ++visible_cnt;
      }
    }

    uint16_t stretch_base = 0;
    uint16_t stretch_rem = 0;
    uint16_t gap_base = _spacing;
    uint16_t gap_rem = 0;

    if (_stretch_main && visible_cnt > 0)
    {
      const uint32_t total_spacing = (visible_cnt > 1) ? static_cast<uint32_t>(visible_cnt - 1) * _spacing : 0U;
      if (avail_main > total_spacing)
      {
        const uint16_t usable = avail_main - static_cast<uint16_t>(total_spacing);
        stretch_base = usable / visible_cnt;
        stretch_rem = usable % visible_cnt;
      }
    }
    else if (_space_evenly && visible_cnt > 0)
    {
      if (avail_main > total_main)
      {
        const uint16_t free_space = avail_main - static_cast<uint16_t>(total_main);
        const uint16_t gaps = visible_cnt + 1;
        gap_base = free_space / gaps;
        gap_rem = free_space % gaps;
        cursor += gap_base + (0 < gap_rem ? 1 : 0);
      }
      else
      {
        gap_base = 0;
      }
    }
    else if (_main_align != ALIGN_START && visible_cnt > 0)
    {
      if (visible_cnt > 1)
        total_main += static_cast<uint32_t>(visible_cnt - 1) * _spacing;

      if (avail_main > total_main)
      {
        const uint16_t free_space = avail_main - static_cast<uint16_t>(total_main);
        if (_main_align == ALIGN_CENTER)
          cursor += free_space / 2;
        else if (_main_align == ALIGN_END)
          cursor += free_space;
      }
    }

    uint16_t visible_idx = 0;
    for (IWidget* widget : _widgets)
    {
      if (widget->getVisibility() == INVISIBLE)
        continue;

      if (visible_idx > 0)
        cursor += gap_base + (visible_idx < gap_rem ? 1 : 0);

      if (_orientation == VERTICAL)
      {
        if (_stretch_main && stretch_base > 0)
          widget->setHeight(stretch_base + (visible_idx < stretch_rem ? 1 : 0));

        if (_stretch_cross && inner_w > 0)
          widget->setWidth(inner_w);

        const uint16_t child_w = widget->getWidth();
        uint16_t x_pos = start_x;

        if (!_stretch_cross && inner_w > child_w)
        {
          if (_cross_align == ALIGN_CENTER)
            x_pos = start_x + (inner_w - child_w) / 2;
          else if (_cross_align == ALIGN_END)
            x_pos = start_x + inner_w - child_w;
        }

        widget->setPos(x_pos, cursor);
        cursor += widget->getHeight();
      }
      else
      {
        if (_stretch_main && stretch_base > 0)
          widget->setWidth(stretch_base + (visible_idx < stretch_rem ? 1 : 0));

        if (_stretch_cross && inner_h > 0)
          widget->setHeight(inner_h);

        const uint16_t child_h = widget->getHeight();
        uint16_t y_pos = start_y;

        if (!_stretch_cross && inner_h > child_h)
        {
          if (_cross_align == ALIGN_CENTER)
            y_pos = start_y + (inner_h - child_h) / 2;
          else if (_cross_align == ALIGN_END)
            y_pos = start_y + inner_h - child_h;
        }

        widget->setPos(cursor, y_pos);
        cursor += widget->getWidth();
      }

      ++visible_idx;
    }
  }

  void LinearLayout::onDraw()
  {
    if (!_is_changed)
    {
      if (_visibility != INVISIBLE && _is_enabled)
      {
        for (IWidget* widget : _widgets)
        {
          if (widget->getVisibility() != INVISIBLE)
            widget->onDraw();
        }
      }
      return;
    }

    _is_changed = false;

    if (_visibility == INVISIBLE)
    {
      hide();
      return;
    }

    clear();
    layoutChildren();

    for (IWidget* widget : _widgets)
    {
      if (widget->getVisibility() != INVISIBLE)
        widget->drawForced();
    }
  }

  void LinearLayout::copyTo(IWidget* widget) const
  {
    IWidgetContainer::copyTo(widget);

    LinearLayout* clone = static_cast<LinearLayout*>(widget);
    clone->_spacing = _spacing;
    clone->_h_padding = _h_padding;
    clone->_v_padding = _v_padding;
    clone->_orientation = _orientation;
    clone->_main_align = _main_align;
    clone->_cross_align = _cross_align;
    clone->_stretch_main = _stretch_main;
    clone->_stretch_cross = _stretch_cross;
    clone->_space_evenly = _space_evenly;
  }

  LinearLayout* LinearLayout::clone(uint16_t id) const
  {
    try
    {
      LinearLayout* clone = new LinearLayout(id);
      copyTo(clone);
      return clone;
    }
    catch (const std::bad_alloc& e)
    {
      log_e("%s", e.what());
      esp_restart();
    }
  }
}  // namespace pixeler
