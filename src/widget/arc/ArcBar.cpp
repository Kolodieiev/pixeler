#include "ArcBar.h"

#include <cmath>

namespace pixeler
{
  static constexpr float MIN_SWEEP_DEG{1.0f};
  static constexpr float MAX_SWEEP_DEG{360.0f};
  static constexpr float ARC_DRAW_EPSILON{0.5f};
  static constexpr float ARC_MIN_DELTA_DEG{0.05f};

  ArcBar::ArcBar(uint16_t widget_ID) : IWidget(widget_ID, TYPE_ARC_BAR) {}

  void ArcBar::setRange(int32_t min, int32_t max)
  {
    if (min == INT32_MAX)
      min = INT32_MAX - 1;

    if (max <= min)
      max = min + 1;

    if (_min_val == min && _max_val == max)
      return;

    _min_val = min;
    _max_val = max;

    if (_value < _min_val)
      _value = _min_val;
    else if (_value > _max_val)
      _value = _max_val;

    _is_first_draw = true;
    _is_changed = true;
  }

  int32_t ArcBar::getMin() const
  {
    return _min_val;
  }

  int32_t ArcBar::getMax() const
  {
    return _max_val;
  }

  void ArcBar::setValue(int32_t value)
  {
    if (value < _min_val)
      value = _min_val;
    else if (value > _max_val)
      value = _max_val;

    if (_value == value)
      return;

    _value = value;
    _is_changed = true;
  }

  int32_t ArcBar::getValue() const
  {
    return _value;
  }

  void ArcBar::setAngles(float start_deg, float sweep_deg)
  {
    if (sweep_deg < MIN_SWEEP_DEG)
      sweep_deg = MIN_SWEEP_DEG;
    else if (sweep_deg > MAX_SWEEP_DEG)
      sweep_deg = MAX_SWEEP_DEG;

    _start_angle = start_deg;
    _sweep_angle = sweep_deg;
    _is_first_draw = true;
    _is_changed = true;
  }

  void ArcBar::setThickness(uint16_t thickness)
  {
    if (thickness == 0)
      thickness = 1;

    if (_thickness == thickness)
      return;

    _thickness = thickness;
    _is_first_draw = true;
    _is_changed = true;
  }

  uint16_t ArcBar::getThickness() const
  {
    return _thickness;
  }

  void ArcBar::setTrackColor(uint16_t color)
  {
    if (_track_color == color)
      return;

    _track_color = color;
    _is_first_draw = true;
    _is_changed = true;
  }

  void ArcBar::setFillColor(uint16_t color)
  {
    if (_fill_color == color)
      return;

    _fill_color = color;
    _is_first_draw = true;
    _is_changed = true;
  }

  void ArcBar::setTextColor(uint16_t color)
  {
    if (_text_color == color)
      return;

    _text_color = color;
    _is_changed = true;
  }

  void ArcBar::setFont(const uint8_t* font)
  {
    if (_font == font)
      return;

    _font = font;
    _is_changed = true;
  }

  void ArcBar::setTextSize(uint8_t size)
  {
    if (size == 0)
      size = 1;

    if (_text_size == size)
      return;

    _text_size = size;
    _is_changed = true;
  }

  void ArcBar::setUnit(const String& unit)
  {
    if (_unit == unit)
      return;

    _unit = unit;
    _is_changed = true;
  }

  void ArcBar::setLabel(const String& label)
  {
    if (_label == label)
      return;

    _label = label;
    if (_label.isEmpty() && !_show_value)
      _is_first_draw = true;

    _is_changed = true;
  }

  void ArcBar::setShowValue(bool state)
  {
    if (_show_value == state)
      return;

    _show_value = state;
    if (!_show_value && _label.isEmpty())
      _is_first_draw = true;

    _is_changed = true;
  }

  void ArcBar::setRoundCaps(bool state)
  {
    if (_round_caps == state)
      return;

    _round_caps = state;
    _is_first_draw = true;
    _is_changed = true;
  }

  void ArcBar::setPadding(uint8_t padding)
  {
    if (_padding == padding)
      return;

    _padding = padding;
    _is_first_draw = true;
    _is_changed = true;
  }

  void ArcBar::drawForced()
  {
    _is_first_draw = true;
    IWidget::drawForced();
  }

  void ArcBar::drawCap(int16_t cx, int16_t cy, float mid_r, float angle_deg, int16_t cap_r, uint16_t color) const
  {
    if (cap_r <= 0)
      return;

    const float rad = angle_deg * DEGTORAD;
    const int16_t cap_x = cx + static_cast<int16_t>(roundf(cosf(rad) * mid_r));
    const int16_t cap_y = cy + static_cast<int16_t>(roundf(sinf(rad) * mid_r));
    _display.fillCircle(cap_x, cap_y, cap_r, color);
  }

  void ArcBar::drawCenterText(int16_t cx, int16_t cy, int16_t inner_r) const
  {
    if (inner_r <= 2 || (_label.isEmpty() && !_show_value))
      return;

    const int16_t box_r = inner_r - 1;
    if (!_is_transparent)
      _display.fillCircle(cx, cy, box_r, _back_color);

    String text;
    if (!_label.isEmpty())
    {
      text = _label;
    }
    else
    {
      text = String(_value);
      if (!_unit.isEmpty())
        text += _unit;
    }

    _display.setFont(_font);
    _display.setTextSize(_text_size);
    _display.setTextColor(_text_color);

    int16_t x1{0};
    int16_t y1{0};
    uint16_t w{0};
    uint16_t h{0};
    _display.calcTextBounds(text.c_str(), 0, 0, x1, y1, w, h);

    const int16_t text_x = cx - static_cast<int16_t>(w / 2) - x1;
    const int16_t text_y = cy - static_cast<int16_t>(h / 2) - y1;
    _display.setTextBound(cx - box_r, cy - box_r, box_r * 2, box_r * 2);
    _display.setCursor(text_x, text_y);
    _display.print(text.c_str());
    _display.resetTextBound();
  }

  void ArcBar::onDraw()
  {
    if (!_is_changed)
      return;

    _is_changed = false;

    if (_visibility == INVISIBLE)
    {
      _is_first_draw = true;
      hide();
      return;
    }

    const uint16_t min_side = _width < _height ? _width : _height;
    const uint16_t inset = (_has_border ? 1 : 0) + _padding;
    if (min_side <= inset * 2 + 4)
      return;

    const int16_t r_out = static_cast<int16_t>(min_side / 2 - inset);
    const int16_t thick = static_cast<int16_t>(_thickness < static_cast<uint16_t>(r_out) ? _thickness : static_cast<uint16_t>(r_out - 1));
    const int16_t r_in = r_out - thick > 1 ? r_out - thick : 1;

    const uint16_t abs_x = getXPos();
    const uint16_t abs_y = getYPos();
    const int16_t cx = static_cast<int16_t>(abs_x + _width / 2);
    const int16_t cy = static_cast<int16_t>(abs_y + _height / 2);

    const float ratio = (static_cast<float>(_value) - static_cast<float>(_min_val)) /
                        (static_cast<float>(_max_val) - static_cast<float>(_min_val));
    const float cur_sweep = _sweep_angle * ratio;

    const bool geom_changed = abs_x != _last_x || abs_y != _last_y ||
                              _width != _last_w || _height != _last_h ||
                              _back_color != _last_back_color ||
                              _has_border != _last_has_border ||
                              _border_color != _last_border_color ||
                              _corner_radius != _last_corner_radius;
    const bool full_redraw = _is_first_draw || _round_caps || geom_changed;
    if (full_redraw)
    {
      clear();

      const float track_end = _start_angle + _sweep_angle;
      const float mid_r = static_cast<float>(r_out + r_in) * 0.5f;
      const int16_t cap_r = (r_out - r_in) / 2;

      if (_value < _max_val)
      {
        _display.fillArc(cx, cy, r_out, r_in, _start_angle, track_end, _track_color);

        if (_round_caps && _sweep_angle < MAX_SWEEP_DEG)
        {
          drawCap(cx, cy, mid_r, _start_angle, cap_r, _track_color);
          drawCap(cx, cy, mid_r, track_end, cap_r, _track_color);
        }
      }

      if (cur_sweep >= ARC_DRAW_EPSILON)
      {
        const float active_end = _start_angle + cur_sweep;
        _display.fillArc(cx, cy, r_out, r_in, _start_angle, active_end, _fill_color);

        if (_round_caps && cur_sweep < MAX_SWEEP_DEG)
        {
          drawCap(cx, cy, mid_r, _start_angle, cap_r, _fill_color);
          drawCap(cx, cy, mid_r, active_end, cap_r, _fill_color);
        }
      }

      _prev_sweep = cur_sweep;
      _last_x = abs_x;
      _last_y = abs_y;
      _last_w = _width;
      _last_h = _height;
      _last_back_color = _back_color;
      _last_has_border = _has_border;
      _last_border_color = _border_color;
      _last_corner_radius = _corner_radius;
      _is_first_draw = false;
    }
    else
    {
      const float delta = cur_sweep - _prev_sweep;
      if (delta >= ARC_DRAW_EPSILON || (_value == _max_val && delta >= ARC_MIN_DELTA_DEG))
      {
        _display.fillArc(cx, cy, r_out, r_in, _start_angle + _prev_sweep, _start_angle + cur_sweep, _fill_color);
        _prev_sweep = cur_sweep;
      }
      else if (delta <= -ARC_DRAW_EPSILON || (_value == _min_val && delta <= -ARC_MIN_DELTA_DEG))
      {
        _display.fillArc(cx, cy, r_out, r_in, _start_angle + cur_sweep, _start_angle + _prev_sweep, _track_color);
        _prev_sweep = cur_sweep;
      }
    }

    drawCenterText(cx, cy, r_in);
  }

  void ArcBar::copyTo(IWidget* widget) const
  {
    IWidget::copyTo(widget);

    ArcBar* clone = static_cast<ArcBar*>(widget);
    clone->_unit = _unit;
    clone->_label = _label;
    clone->_font = _font;
    clone->_min_val = _min_val;
    clone->_max_val = _max_val;
    clone->_value = _value;
    clone->_start_angle = _start_angle;
    clone->_sweep_angle = _sweep_angle;
    clone->_prev_sweep = 0.0f;
    clone->_thickness = _thickness;
    clone->_track_color = _track_color;
    clone->_fill_color = _fill_color;
    clone->_text_color = _text_color;
    clone->_text_size = _text_size;
    clone->_padding = _padding;
    clone->_show_value = _show_value;
    clone->_round_caps = _round_caps;
    clone->_is_first_draw = true;
  }

  ArcBar* ArcBar::clone(uint16_t id) const
  {
    try
    {
      ArcBar* clone = new ArcBar(id);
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
