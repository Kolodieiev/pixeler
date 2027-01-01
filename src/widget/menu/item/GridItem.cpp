#include "GridItem.h"

namespace pixeler
{
  GridItem::GridItem(uint16_t widget_ID) : MenuItem(widget_ID, TYPE_GRID_ITEM)
  {
    _label->setAlign(ALIGN_CENTER);
    _label->setGravity(GRAVITY_CENTER);
    _label->setTransparent(true);
  }

  void GridItem::setSpacing(uint8_t spacing)
  {
    if (_spacing == spacing)
      return;

    _spacing = spacing;
    _is_changed = true;
  }

  void GridItem::setPadding(uint8_t padding)
  {
    if (_padding == padding)
      return;

    _padding = padding;
    _is_changed = true;
  }

  void GridItem::onDraw()
  {
    const bool has_text = !_label->getText().isEmpty();

    if (!_is_changed)
    {
      if (_visibility != INVISIBLE)
      {
        if (_image)
          _image->onDraw();

        if (has_text)
          _label->onDraw();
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

    const uint16_t inset = (_has_border ? 1 : 0) + _padding;
    const uint16_t inner_w = _width > inset * 2 ? _width - inset * 2 : 0;
    const uint16_t inner_h = _height > inset * 2 ? _height - inset * 2 : 0;

    if (_has_focus && _need_change_back)
      _label->setFocus();
    else
      _label->removeFocus();

    _label->setBackColor(_back_color);

    if (_image && has_text)
    {
      const uint16_t img_w = _image->getWidth();
      const uint16_t img_h = _image->getHeight();
      const uint16_t lbl_h = _label->getHeight();
      const uint16_t total_h = img_h + _spacing + lbl_h;

      const uint16_t start_y = inset + (inner_h > total_h ? (inner_h - total_h) / 2 : 0);
      const uint16_t img_x = _width > img_w ? (_width - img_w) / 2 : 0;

      _image->setPos(img_x, start_y);
      _image->setBackColor(_back_color);
      _image->onDraw();

      const uint16_t lbl_y = start_y + img_h + _spacing;
      if (inner_w > 0 && lbl_y < _height)
      {
        _label->setPos(inset, lbl_y);
        _label->setWidth(inner_w);
        _label->onDraw();
      }
    }
    else if (_image)
    {
      const uint16_t img_w = _image->getWidth();
      const uint16_t img_h = _image->getHeight();
      const uint16_t img_x = _width > img_w ? (_width - img_w) / 2 : 0;
      const uint16_t img_y = _height > img_h ? (_height - img_h) / 2 : 0;

      _image->setPos(img_x, img_y);
      _image->setBackColor(_back_color);
      _image->onDraw();
    }
    else if (has_text && inner_w > 0 && inner_h > 0)
    {
      _label->setPos(inset, inset);
      _label->setWidth(inner_w);
      _label->setHeight(inner_h);
      _label->onDraw();
    }
  }

  void GridItem::copyTo(IWidget* widget) const
  {
    MenuItem::copyTo(widget);

    GridItem* clone = static_cast<GridItem*>(widget);
    clone->_spacing = _spacing;
    clone->_padding = _padding;
  }

  GridItem* GridItem::clone(uint16_t id) const
  {
    try
    {
      GridItem* clone = new GridItem(id);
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
