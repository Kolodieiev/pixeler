#include "GridMenu.h"

namespace pixeler
{
  GridMenu::GridMenu(uint16_t widget_ID) : IWidgetContainer(widget_ID, TYPE_GRID_MENU) {}

  void GridMenu::addItem(MenuItem* item)
  {
    addWidget(item);
  }

  void GridMenu::delWidgets()
  {
    IWidgetContainer::delWidgets();
    _first_row = 0;
    _cur_focus_pos = 0;
  }

  uint16_t GridMenu::getTotalRows() const
  {
    return (_widgets.size() + _cols - 1) / _cols;
  }

  void GridMenu::focusFirstVisible()
  {
    const uint16_t first_idx = _first_row * _cols;
    if (!_has_touch_support && first_idx < _widgets.size() && _cur_focus_pos != first_idx)
    {
      _widgets[_cur_focus_pos]->removeFocus();
      _cur_focus_pos = first_idx;
      _widgets[_cur_focus_pos]->setFocus();
    }
  }

  bool GridMenu::delWidgetByID(uint16_t widget_ID)
  {
    size_t deleted_idx = _widgets.size();
    for (size_t i = 0; i < _widgets.size(); ++i)
    {
      if (_widgets[i]->getID() == widget_ID)
      {
        deleted_idx = i;
        break;
      }
    }

    if (deleted_idx == _widgets.size() || !IWidgetContainer::delWidgetByID(widget_ID))
      return false;

    if (_widgets.empty())
    {
      _first_row = 0;
      _cur_focus_pos = 0;
      return true;
    }

    if (deleted_idx < _cur_focus_pos)
      --_cur_focus_pos;
    else if (_cur_focus_pos >= _widgets.size())
      _cur_focus_pos = _widgets.size() - 1;

    const uint16_t total_rows = getTotalRows();
    if (_first_row >= total_rows)
      _first_row = total_rows > _rows ? total_rows - _rows : 0;

    if (!_has_touch_support)
      _widgets[_cur_focus_pos]->setFocus();

    return true;
  }

  void GridMenu::setColumns(uint16_t cols)
  {
    if (cols == 0)
      cols = 1;

    if (_cols == cols)
      return;

    _cols = cols;
    const uint16_t cur_row = _cur_focus_pos / _cols;
    _first_row = cur_row >= _rows ? cur_row - _rows + 1 : 0;
    _is_changed = true;
  }

  uint16_t GridMenu::getColumns() const
  {
    return _cols;
  }

  void GridMenu::setRows(uint16_t rows)
  {
    if (rows == 0)
      rows = 1;

    if (_rows == rows)
      return;

    _rows = rows;
    const uint16_t cur_row = _cur_focus_pos / _cols;
    _first_row = cur_row >= _rows ? cur_row - _rows + 1 : 0;
    _is_changed = true;
  }

  uint16_t GridMenu::getRows() const
  {
    return _rows;
  }

  void GridMenu::setSpacing(uint16_t spacing)
  {
    if (_h_spacing == spacing && _v_spacing == spacing)
      return;

    _h_spacing = spacing;
    _v_spacing = spacing;
    _is_changed = true;
  }

  void GridMenu::setHSpacing(uint16_t spacing)
  {
    if (_h_spacing == spacing)
      return;

    _h_spacing = spacing;
    _is_changed = true;
  }

  void GridMenu::setVSpacing(uint16_t spacing)
  {
    if (_v_spacing == spacing)
      return;

    _v_spacing = spacing;
    _is_changed = true;
  }

  void GridMenu::setPadding(uint8_t padding)
  {
    if (_padding == padding)
      return;

    _padding = padding;
    _is_changed = true;
  }

  void GridMenu::setLooped(bool state)
  {
    _is_loop_enbl = state;
  }

  void GridMenu::setTouchSupport(bool state)
  {
    if (_has_touch_support == state)
      return;

    _has_touch_support = state;

    if (!_widgets.empty())
    {
      _widgets[_cur_focus_pos]->removeFocus();
      _cur_focus_pos = 0;
      _first_row = 0;

      if (!_has_touch_support)
        _widgets[_cur_focus_pos]->setFocus();
    }

    _is_changed = true;
  }

  void GridMenu::applyFocusChange(uint16_t old_pos)
  {
    _widgets[old_pos]->removeFocus();
    _widgets[_cur_focus_pos]->setFocus();

    const uint16_t cur_row = _cur_focus_pos / _cols;
    if (cur_row < _first_row)
    {
      _first_row = cur_row;
      _is_changed = true;
    }
    else if (cur_row >= _first_row + _rows)
    {
      _first_row = cur_row - _rows + 1;
      _is_changed = true;
    }
  }

  bool GridMenu::focusLeft()
  {
    const size_t total = _widgets.size();
    if (_has_touch_support || total < 2)
      return false;

    const uint16_t old_pos = _cur_focus_pos;
    if (_cur_focus_pos > 0)
      --_cur_focus_pos;
    else if (_is_loop_enbl)
      _cur_focus_pos = total - 1;
    else
      return false;

    applyFocusChange(old_pos);
    return true;
  }

  bool GridMenu::focusRight()
  {
    const size_t total = _widgets.size();
    if (_has_touch_support || total < 2)
      return false;

    const uint16_t old_pos = _cur_focus_pos;
    if (_cur_focus_pos + 1 < total)
      ++_cur_focus_pos;
    else if (_is_loop_enbl)
      _cur_focus_pos = 0;
    else
      return false;

    applyFocusChange(old_pos);
    return true;
  }

  bool GridMenu::focusUp()
  {
    const size_t total = _widgets.size();
    if (_has_touch_support || total == 0)
      return false;

    const uint16_t old_pos = _cur_focus_pos;
    if (_cur_focus_pos >= _cols)
    {
      _cur_focus_pos -= _cols;
    }
    else if (_is_loop_enbl)
    {
      const uint16_t total_rows = getTotalRows();
      const uint16_t col = _cur_focus_pos % _cols;
      const uint16_t target = (total_rows - 1) * _cols + col;
      _cur_focus_pos = target < total ? target : static_cast<uint16_t>(total - 1);
      if (_cur_focus_pos == old_pos)
        return false;
    }
    else
    {
      return false;
    }

    applyFocusChange(old_pos);
    return true;
  }

  bool GridMenu::focusDown()
  {
    const size_t total = _widgets.size();
    if (_has_touch_support || total == 0)
      return false;

    const uint16_t old_pos = _cur_focus_pos;
    const uint16_t total_rows = getTotalRows();
    const uint16_t cur_row = _cur_focus_pos / _cols;

    if (_cur_focus_pos + _cols < total)
    {
      _cur_focus_pos += _cols;
    }
    else if (cur_row + 1 < total_rows)
    {
      _cur_focus_pos = total - 1;
    }
    else if (_is_loop_enbl)
    {
      const uint16_t col = _cur_focus_pos % _cols;
      _cur_focus_pos = col < total ? col : 0;
      if (_cur_focus_pos == old_pos)
        return false;
    }
    else
    {
      return false;
    }

    applyFocusChange(old_pos);
    return true;
  }

  bool GridMenu::pageUp()
  {
    const size_t total = _widgets.size();
    if (total == 0)
      return false;

    const uint16_t total_rows = getTotalRows();
    if (_first_row > 0)
    {
      _first_row = _first_row >= _rows ? _first_row - _rows : 0;
    }
    else if (_is_loop_enbl && total_rows > _rows)
    {
      _first_row = ((total_rows - 1) / _rows) * _rows;
    }
    else
    {
      return false;
    }

    focusFirstVisible();
    _is_changed = true;
    return true;
  }

  bool GridMenu::pageDown()
  {
    const size_t total = _widgets.size();
    if (total == 0)
      return false;

    const uint16_t total_rows = getTotalRows();
    if (_first_row + _rows < total_rows)
      _first_row += _rows;
    else if (_is_loop_enbl && _first_row > 0)
      _first_row = 0;
    else
      return false;

    focusFirstVisible();
    _is_changed = true;
    return true;
  }

  void GridMenu::setCurrFocusPos(uint16_t focus_pos)
  {
    const size_t total = _widgets.size();
    if (_has_touch_support || total == 0 || _cur_focus_pos == focus_pos || focus_pos >= total)
      return;

    const uint16_t old_pos = _cur_focus_pos;
    _cur_focus_pos = focus_pos;
    applyFocusChange(old_pos);
  }

  uint16_t GridMenu::getCurrItemID() const
  {
    if (_has_touch_support || _widgets.empty())
      return 0;

    return _widgets[_cur_focus_pos]->getID();
  }

  uint16_t GridMenu::getCurrFocusPos() const
  {
    return _cur_focus_pos;
  }

  String GridMenu::getCurrItemText() const
  {
    if (_has_touch_support || _widgets.empty())
      return emptyString;

    const MenuItem* item = static_cast<MenuItem*>(_widgets[_cur_focus_pos]);
    return item->getText();
  }

  IWidget* GridMenu::getCurrItem()
  {
    if (_has_touch_support || _widgets.empty())
      return nullptr;

    return _widgets[_cur_focus_pos];
  }

  uint16_t GridMenu::getItemsPerPage() const
  {
    return _cols * _rows;
  }

  uint16_t GridMenu::getPagesCount() const
  {
    if (_widgets.empty())
      return 0;

    const uint16_t capacity = getItemsPerPage();
    return (_widgets.size() + capacity - 1) / capacity;
  }

  uint16_t GridMenu::getPageNum() const
  {
    if (_widgets.empty())
      return 0;

    return _first_row / _rows;
  }

  void GridMenu::setPageNum(uint16_t page_pos)
  {
    if (_widgets.empty())
      return;

    const uint16_t max_pages = getPagesCount();
    const uint16_t clamped_page = page_pos >= max_pages ? max_pages - 1 : page_pos;
    const uint16_t new_first_row = clamped_page * _rows;

    if (_first_row == new_first_row)
      return;

    _first_row = new_first_row;
    focusFirstVisible();
    _is_changed = true;
  }

  void GridMenu::getVisibleRange(uint16_t& first_idx, uint16_t& end_idx) const
  {
    const size_t total = _widgets.size();
    first_idx = _first_row * _cols;
    if (first_idx >= total)
    {
      first_idx = 0;
      end_idx = 0;
      return;
    }

    const uint32_t page_end = static_cast<uint32_t>(first_idx) + getItemsPerPage();
    end_idx = page_end < total ? static_cast<uint16_t>(page_end) : static_cast<uint16_t>(total);
  }

  void GridMenu::onDraw()
  {
    if (!_is_changed)
    {
      if (_visibility != INVISIBLE && _is_enabled)
      {
        uint16_t first_idx{0};
        uint16_t end_idx{0};
        getVisibleRange(first_idx, end_idx);
        for (uint16_t i = first_idx; i < end_idx; ++i)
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

    clear();

    const size_t total = _widgets.size();
    if (total == 0)
      return;

    const uint16_t total_rows = getTotalRows();
    if (_first_row >= total_rows)
      _first_row = total_rows > _rows ? total_rows - _rows : 0;

    if (!_has_touch_support)
    {
      if (_cur_focus_pos >= total)
        _cur_focus_pos = total - 1;

      _widgets[_cur_focus_pos]->setFocus();
    }

    const uint32_t inset = (_has_border ? 1U : 0U) + _padding;
    const uint32_t total_h_space = (_cols > 1) ? static_cast<uint32_t>(_cols - 1) * _h_spacing : 0U;
    const uint32_t total_v_space = (_rows > 1) ? static_cast<uint32_t>(_rows - 1) * _v_spacing : 0U;

    if (_width <= inset * 2 + total_h_space || _height <= inset * 2 + total_v_space)
      return;

    const uint16_t item_w = static_cast<uint16_t>((_width - inset * 2 - total_h_space) / _cols);
    const uint16_t item_h = static_cast<uint16_t>((_height - inset * 2 - total_v_space) / _rows);

    if (item_w == 0 || item_h == 0)
      return;

    uint16_t first_idx{0};
    uint16_t end_idx{0};
    getVisibleRange(first_idx, end_idx);

    const uint16_t x_step = item_w + _h_spacing;
    const uint16_t y_step = item_h + _v_spacing;

    for (uint16_t i = first_idx; i < end_idx; ++i)
    {
      const uint16_t rel = i - first_idx;
      const uint16_t col = rel % _cols;
      const uint16_t row = rel / _cols;

      IWidget* item = _widgets[i];
      item->setPos(inset + col * x_step, inset + row * y_step);
      item->setWidth(item_w);
      item->setHeight(item_h);
      item->drawForced();
    }
  }

  IWidget* GridMenu::findTouchableAt(uint16_t x, uint16_t y)
  {
    if (!_is_enabled || !_is_touchable || _visibility == INVISIBLE || !hitTest(x, y))
      return nullptr;

    uint16_t first_idx{0};
    uint16_t end_idx{0};
    getVisibleRange(first_idx, end_idx);

    for (uint16_t i = first_idx; i < end_idx; ++i)
    {
      if (_widgets[i]->getVisibility() != INVISIBLE && _widgets[i]->hitTest(x, y))
        return _widgets[i];
    }

    return this;
  }

  void GridMenu::copyTo(IWidget* widget) const
  {
    IWidgetContainer::copyTo(widget);

    GridMenu* clone = static_cast<GridMenu*>(widget);
    clone->_cols = _cols;
    clone->_rows = _rows;
    clone->_h_spacing = _h_spacing;
    clone->_v_spacing = _v_spacing;
    clone->_first_row = _first_row;
    clone->_cur_focus_pos = _cur_focus_pos;
    clone->_padding = _padding;
    clone->_is_loop_enbl = _is_loop_enbl;
    clone->_has_touch_support = _has_touch_support;
  }

  GridMenu* GridMenu::clone(uint16_t id) const
  {
    try
    {
      GridMenu* clone = new GridMenu(id);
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
