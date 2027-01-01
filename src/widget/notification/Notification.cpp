#include "Notification.h"

namespace pixeler
{
  static constexpr uint8_t DEFAULT_PADDING{10};
  static constexpr uint8_t DEFAULT_H_MARGIN_DIV{10};
  static constexpr uint8_t DEFAULT_V_MARGIN_DIV{8};

  Notification::Notification(uint16_t widget_ID) : IWidget(widget_ID, TYPE_NOTIFICATION),
                                                   _padding{DEFAULT_PADDING}
  {
    setBorderColor(COLOR_ORANGE);
    setBorder(true);

    _left_lbl = new Label(1);
    _left_lbl->setParent(this);
    _left_lbl->setTransparent(true);
    _left_lbl->setAlign(ALIGN_CENTER);
    _left_lbl->setGravity(GRAVITY_CENTER);

    _right_lbl = _left_lbl->clone(1);

    _msg_lbl = _left_lbl->clone(1);
    _msg_lbl->setMultiline(true);

    _title_lbl = _left_lbl->clone(1);
    _title_lbl->setAutoscroll(true);

    const uint16_t h_margin = UI_WIDTH / DEFAULT_H_MARGIN_DIV;
    const uint16_t v_margin = UI_HEIGHT / DEFAULT_V_MARGIN_DIV;
    _width = UI_WIDTH > h_margin * 2 ? UI_WIDTH - h_margin * 2 : UI_WIDTH;
    _height = UI_HEIGHT > v_margin * 2 ? UI_HEIGHT - v_margin * 2 : UI_HEIGHT;
    center();
  }

  Notification::~Notification()
  {
    delete _title_lbl;
    delete _msg_lbl;
    delete _left_lbl;
    delete _right_lbl;
  }

  void Notification::onDraw()
  {
    clear();

    const uint16_t border_inset = _has_border ? 1 : 0;
    const uint16_t corner_inset = _corner_radius > 2 ? _corner_radius / 2 : 0;
    const uint16_t inner_x = border_inset + corner_inset;
    const uint16_t inner_y = border_inset + (corner_inset > 0 ? corner_inset / 2 : 0);

    if (_width <= inner_x * 2 || _height <= inner_y * 2)
      return;

    const uint16_t inner_w = _width - inner_x * 2;
    const uint16_t inner_h = _height - inner_y * 2;

    const bool has_title = !_title_lbl->getText().isEmpty();
    const bool has_left = !_left_lbl->getText().isEmpty();
    const bool has_right = !_right_lbl->getText().isEmpty();
    const bool has_buttons = has_left || has_right;

    const uint16_t title_h = has_title ? _title_lbl->getHeight() : 0;
    const uint16_t left_h = _left_lbl->getHeight();
    const uint16_t right_h = _right_lbl->getHeight();
    const uint16_t btn_h = has_buttons ? (left_h > right_h ? left_h : right_h) : 0;

    uint16_t msg_top = inner_y;
    uint16_t msg_bottom = inner_y + inner_h;

    if (has_title && title_h < inner_h)
    {
      _title_lbl->setPos(inner_x, inner_y);
      _title_lbl->setWidth(inner_w);
      _title_lbl->onDraw();
      msg_top = inner_y + title_h + 1;

      if (_show_dividers && msg_top < msg_bottom)
      {
        const int16_t abs_x = static_cast<int16_t>(getXPos() + inner_x);
        const int16_t abs_y = static_cast<int16_t>(getYPos() + msg_top);
        _display.drawLine(abs_x, abs_y, abs_x + static_cast<int16_t>(inner_w) - 1, abs_y, _divider_color);
        ++msg_top;
      }
    }

    if (has_buttons && btn_h < inner_h && (inner_y + inner_h - btn_h) > msg_top)
    {
      const uint16_t btn_y = inner_y + inner_h - btn_h;
      msg_bottom = btn_y > 1 ? btn_y - 1 : btn_y;

      if (_show_dividers && msg_bottom > msg_top)
      {
        const int16_t abs_x = static_cast<int16_t>(getXPos() + inner_x);
        const int16_t abs_y = static_cast<int16_t>(getYPos() + msg_bottom);
        _display.drawLine(abs_x, abs_y, abs_x + static_cast<int16_t>(inner_w) - 1, abs_y, _divider_color);
        --msg_bottom;
      }

      if (has_left && has_right)
      {
        const uint16_t half_w = inner_w / 2;
        _left_lbl->setPos(inner_x, btn_y);
        _left_lbl->setWidth(half_w);
        _left_lbl->onDraw();

        _right_lbl->setPos(inner_x + half_w, btn_y);
        _right_lbl->setWidth(inner_w - half_w);
        _right_lbl->onDraw();
      }
      else if (has_left)
      {
        _left_lbl->setPos(inner_x, btn_y);
        _left_lbl->setWidth(inner_w);
        _left_lbl->onDraw();
      }
      else
      {
        _right_lbl->setPos(inner_x, btn_y);
        _right_lbl->setWidth(inner_w);
        _right_lbl->onDraw();
      }
    }

    if (!_msg_lbl->getText().isEmpty() && msg_bottom > msg_top)
    {
      const uint16_t msg_h = msg_bottom - msg_top;
      const uint16_t msg_pad = inner_x > _padding ? inner_x : _padding;
      if (_width > msg_pad * 2)
      {
        _msg_lbl->setPos(msg_pad, msg_top);
        _msg_lbl->setWidth(_width - msg_pad * 2);
        _msg_lbl->setHeight(msg_h);
        _msg_lbl->onDraw();
      }
    }
  }

  Notification* Notification::clone(uint16_t id) const
  {
    log_e("Клонування цього віджета неможливе");
    esp_restart();
    return nullptr;
  }

  void Notification::setTitleText(const String& str)
  {
    _title_lbl->setText(str);
  }

  void Notification::setMsgText(const String& str)
  {
    _msg_lbl->setText(str);
  }

  void Notification::setLeftText(const String& str)
  {
    _left_lbl->setText(str);
  }

  void Notification::setRightText(const String& str)
  {
    _right_lbl->setText(str);
  }

  void Notification::setTextColor(uint16_t color)
  {
    _title_lbl->setTextColor(color);
    _msg_lbl->setTextColor(color);
    _left_lbl->setTextColor(color);
    _right_lbl->setTextColor(color);
  }

  void Notification::setFont(const uint8_t* font)
  {
    _title_lbl->setFont(font);
    _msg_lbl->setFont(font);
    _left_lbl->setFont(font);
    _right_lbl->setFont(font);
  }

  void Notification::setPadding(uint8_t padding)
  {
    _padding = padding;
    _is_changed = true;
  }

  void Notification::setDividerColor(uint16_t color)
  {
    _divider_color = color;
    _is_changed = true;
  }

  void Notification::setShowDividers(bool state)
  {
    _show_dividers = state;
    _is_changed = true;
  }

  void Notification::center()
  {
    _x_pos = UI_WIDTH > _width ? (UI_WIDTH - _width) / 2 : 0;
    _y_pos = UI_HEIGHT > _height ? (UI_HEIGHT - _height) / 2 : 0;
    _is_changed = true;
  }

  Label* Notification::getTitleLbl()
  {
    return _title_lbl;
  }

  Label* Notification::getMsgLbl()
  {
    return _msg_lbl;
  }

  Label* Notification::getLeftLbl()
  {
    return _left_lbl;
  }

  Label* Notification::getRightLbl()
  {
    return _right_lbl;
  }

}  // namespace pixeler
