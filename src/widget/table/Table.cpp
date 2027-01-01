#include "Table.h"

namespace pixeler
{
  static constexpr uint16_t AUTO_ROW_V_PADDING{6};

  Table::Table(uint16_t widget_ID) : IWidget(widget_ID, TYPE_TABLE)
  {
    _focus_back_color = COLOR_BLUE;
    setColumns(2);
    updateFontMetrics();
  }

  void Table::updateFontMetrics()
  {
    int16_t x1{0};
    uint16_t w{0};
    _display.setFont(_font);
    _display.setTextSize(_text_size);
    _display.calcTextBounds("Йg", 0, 0, x1, _y_char_offset, w, _char_hgt);
  }

  uint16_t Table::getEffectiveRowHeight() const
  {
    if (_row_height > 0)
      return _row_height;

    return _char_hgt + AUTO_ROW_V_PADDING;
  }

  void Table::setColumns(uint8_t cols)
  {
    if (cols == 0)
      cols = 1;

    _cols = cols;
    _headers.assign(_cols, emptyString);
    _col_weights.assign(_cols, 1);
    _col_aligns.assign(_cols, ALIGN_START);
    _col_x.assign(_cols, 0);
    _col_w.assign(_cols, 0);
    _rows.clear();
    _first_row = 0;
    _selected_row = 0;
    _is_changed = true;
  }

  uint8_t Table::getColumns() const
  {
    return _cols;
  }

  void Table::setColumnWeight(uint8_t col, uint8_t weight)
  {
    if (col >= _cols)
      return;

    if (weight == 0)
      weight = 1;

    if (_col_weights[col] == weight)
      return;

    _col_weights[col] = weight;
    _is_changed = true;
  }

  void Table::setColumnAlign(uint8_t col, Alignment align)
  {
    if (col >= _cols || _col_aligns[col] == align)
      return;

    _col_aligns[col] = align;
    _is_changed = true;
  }

  void Table::setHeader(uint8_t col, const String& text)
  {
    if (col >= _cols)
      return;

    if (_show_header && _headers[col] == text)
      return;

    _headers[col] = text;
    _show_header = true;
    _is_changed = true;
  }

  void Table::setShowHeader(bool state)
  {
    if (_show_header == state)
      return;

    _show_header = state;
    _is_changed = true;
  }

  void Table::addRow(const std::vector<String>& cells)
  {
    std::vector<String> row(_cols);
    const size_t count = cells.size() < _cols ? cells.size() : _cols;
    for (size_t i = 0; i < count; ++i)
      row[i] = cells[i];

    _rows.push_back(std::move(row));
    _is_changed = true;
  }

  void Table::addRow(const String& key, const String& value)
  {
    std::vector<String> row(_cols);
    row[0] = key;
    if (_cols > 1)
      row[1] = value;

    _rows.push_back(std::move(row));
    _is_changed = true;
  }

  void Table::setCell(uint16_t row, uint8_t col, const String& text)
  {
    if (row >= _rows.size() || col >= _cols)
      return;

    if (_rows[row][col] == text)
      return;

    _rows[row][col] = text;
    const uint16_t visible = getVisibleRows();
    if (visible == 0 || (row >= _first_row && row < _first_row + visible))
      _is_changed = true;
  }

  const String& Table::getCell(uint16_t row, uint8_t col) const
  {
    if (row >= _rows.size() || col >= _cols)
      return emptyString;

    return _rows[row][col];
  }

  void Table::clearRows()
  {
    if (_rows.empty())
      return;

    _rows.clear();
    _first_row = 0;
    _selected_row = 0;
    _is_changed = true;
  }

  uint16_t Table::getRowCount() const
  {
    return _rows.size();
  }

  uint16_t Table::getVisibleRows() const
  {
    const uint16_t border_inset = _has_border ? 1 : 0;
    if (_height <= border_inset * 2)
      return 0;

    const uint16_t inner_h = _height - border_inset * 2;
    const uint16_t row_h = getEffectiveRowHeight();
    if (row_h == 0)
      return 0;

    const uint16_t header_h = _show_header ? row_h : 0;
    if (inner_h <= header_h)
      return 0;

    return (inner_h - header_h) / row_h;
  }

  bool Table::scrollUp()
  {
    if (_first_row == 0)
      return false;

    --_first_row;
    _is_changed = true;
    return true;
  }

  bool Table::scrollDown()
  {
    const uint16_t visible = getVisibleRows();
    if (visible == 0 || _rows.size() <= visible || _first_row + visible >= _rows.size())
      return false;

    ++_first_row;
    _is_changed = true;
    return true;
  }

  void Table::setSelectable(bool state)
  {
    if (_is_selectable == state)
      return;

    _is_selectable = state;
    _is_changed = true;
  }

  bool Table::focusUp()
  {
    if (!_is_selectable || _rows.empty() || _selected_row == 0)
      return false;

    --_selected_row;
    if (_selected_row < _first_row)
      _first_row = _selected_row;

    _is_changed = true;
    return true;
  }

  bool Table::focusDown()
  {
    if (!_is_selectable || _rows.empty() || _selected_row + 1 >= _rows.size())
      return false;

    ++_selected_row;
    const uint16_t visible = getVisibleRows();
    if (visible > 0 && _selected_row >= _first_row + visible)
      _first_row = _selected_row - visible + 1;

    _is_changed = true;
    return true;
  }

  uint16_t Table::getSelectedRow() const
  {
    return _selected_row;
  }

  void Table::setSelectedRow(uint16_t row)
  {
    if (_rows.empty() || row >= _rows.size())
      return;

    const uint16_t old_selected = _selected_row;
    const uint16_t old_first = _first_row;

    _selected_row = row;
    const uint16_t visible = getVisibleRows();
    if (visible > 0)
    {
      if (_selected_row < _first_row)
        _first_row = _selected_row;
      else if (_selected_row >= _first_row + visible)
        _first_row = _selected_row - visible + 1;
    }

    if (_selected_row != old_selected || _first_row != old_first)
      _is_changed = true;
  }

  void Table::setFont(const uint8_t* font)
  {
    if (_font == font)
      return;

    _font = font;
    updateFontMetrics();
    _is_changed = true;
  }

  void Table::setTextSize(uint8_t size)
  {
    if (size == 0)
      size = 1;

    if (_text_size == size)
      return;

    _text_size = size;
    updateFontMetrics();
    _is_changed = true;
  }

  void Table::setTextColor(uint16_t color)
  {
    if (_text_color == color)
      return;

    _text_color = color;
    _is_changed = true;
  }

  void Table::setHeaderBackColor(uint16_t color)
  {
    if (_header_back_color == color)
      return;

    _header_back_color = color;
    _is_changed = true;
  }

  void Table::setHeaderTextColor(uint16_t color)
  {
    if (_header_text_color == color)
      return;

    _header_text_color = color;
    _is_changed = true;
  }

  void Table::setAltRowBackColor(uint16_t color)
  {
    if (_alt_row_back_color == color)
      return;

    _alt_row_back_color = color;
    _is_changed = true;
  }

  void Table::setUseAltRowColor(bool state)
  {
    if (_use_alt_row_color == state)
      return;

    _use_alt_row_color = state;
    _is_changed = true;
  }

  void Table::setGridColor(uint16_t color)
  {
    if (_grid_color == color)
      return;

    _grid_color = color;
    _is_changed = true;
  }

  void Table::setShowGrid(bool state)
  {
    if (_show_grid == state)
      return;

    _show_grid = state;
    _is_changed = true;
  }

  void Table::setRowHeight(uint16_t height)
  {
    if (_row_height == height)
      return;

    _row_height = height;
    _is_changed = true;
  }

  void Table::setCellPadding(uint8_t padding)
  {
    if (_cell_padding == padding)
      return;

    _cell_padding = padding;
    _is_changed = true;
  }

  void Table::drawCellText(const String& text, uint16_t x, uint16_t y, uint16_t w, uint16_t h, Alignment align, uint16_t color) const
  {
    if (text.isEmpty() || w <= _cell_padding * 2 || h == 0)
      return;

    _display.setFont(_font);
    _display.setTextSize(_text_size);
    _display.setTextColor(color);

    int16_t x1{0};
    int16_t y1{0};
    uint16_t text_w{0};
    uint16_t text_h{0};
    _display.calcTextBounds(text.c_str(), 0, 0, x1, y1, text_w, text_h);

    const uint16_t avail_w = w - _cell_padding * 2;
    int16_t text_x = static_cast<int16_t>(x + _cell_padding) - (x1 < 0 ? x1 : 0);

    if (text_w <= avail_w)
    {
      if (align == ALIGN_CENTER)
        text_x = static_cast<int16_t>(x + _cell_padding + (avail_w - text_w) / 2) - x1;
      else if (align == ALIGN_END)
        text_x = static_cast<int16_t>(x + w - _cell_padding) - static_cast<int16_t>(text_w) - x1 - 1;
    }

    const int16_t y_offset = h > _char_hgt ? static_cast<int16_t>((h - _char_hgt) / 2) : 0;
    const int16_t text_y = static_cast<int16_t>(y) + y_offset - _y_char_offset;

    _display.setTextBound(x + _cell_padding, y, avail_w, h);
    _display.setCursor(text_x, text_y);
    _display.print(text.c_str());
    _display.resetTextBound();
  }

  bool Table::updateColumnLayout(uint16_t abs_x, uint16_t inner_w)
  {
    uint32_t total_weight = 0;
    for (uint8_t c = 0; c < _cols; ++c)
      total_weight += _col_weights[c];

    if (total_weight == 0)
      return false;

    uint16_t cur_x = abs_x;
    uint16_t used_w = 0;

    for (uint8_t c = 0; c < _cols; ++c)
    {
      _col_x[c] = cur_x;
      if (c + 1 == _cols)
        _col_w[c] = inner_w > used_w ? inner_w - used_w : 0;
      else
        _col_w[c] = static_cast<uint16_t>(static_cast<uint32_t>(inner_w) * _col_weights[c] / total_weight);

      cur_x += _col_w[c];
      used_w += _col_w[c];
    }

    return true;
  }

  void Table::onDraw()
  {
    if (!_is_changed)
      return;

    _is_changed = false;

    if (_visibility == INVISIBLE)
    {
      hide();
      return;
    }

    clear();

    const uint16_t border_inset = _has_border ? 1 : 0;
    if (_width <= border_inset * 2 || _height <= border_inset * 2)
      return;

    const uint16_t abs_x = getXPos() + border_inset;
    const uint16_t abs_y = getYPos() + border_inset;
    const uint16_t inner_w = _width - border_inset * 2;
    const uint16_t inner_h = _height - border_inset * 2;
    const uint16_t row_h = getEffectiveRowHeight();

    if (row_h == 0 || !updateColumnLayout(abs_x, inner_w))
      return;

    uint16_t cur_y = abs_y;

    if (_show_header && row_h <= inner_h)
    {
      _display.fillRect(abs_x, cur_y, inner_w, row_h, _header_back_color);

      for (uint8_t c = 0; c < _cols; ++c)
        drawCellText(_headers[c], _col_x[c], cur_y, _col_w[c], row_h, _col_aligns[c], _header_text_color);

      cur_y += row_h;

      if (_show_grid && cur_y < abs_y + inner_h)
        _display.drawLine(abs_x, cur_y - 1, abs_x + inner_w - 1, cur_y - 1, _grid_color);
    }

    const uint16_t visible_rows = getVisibleRows();
    if (!_rows.empty())
    {
      if (_selected_row >= _rows.size())
        _selected_row = _rows.size() - 1;

      const uint16_t max_first = _rows.size() > visible_rows ? static_cast<uint16_t>(_rows.size() - visible_rows) : 0;
      if (_first_row > max_first)
        _first_row = max_first;
    }

    const uint16_t end_row = (_first_row + visible_rows < _rows.size()) ? (_first_row + visible_rows) : static_cast<uint16_t>(_rows.size());
    const uint16_t content_bottom = cur_y + (end_row - _first_row) * row_h;

    for (uint16_t r = _first_row; r < end_row; ++r)
    {
      const bool is_selected = _is_selectable && (r == _selected_row);
      if (is_selected)
        _display.fillRect(abs_x, cur_y, inner_w, row_h, _focus_back_color);
      else if (_use_alt_row_color && (r & 1))
        _display.fillRect(abs_x, cur_y, inner_w, row_h, _alt_row_back_color);

      for (uint8_t c = 0; c < _cols; ++c)
        drawCellText(_rows[r][c], _col_x[c], cur_y, _col_w[c], row_h, _col_aligns[c], _text_color);

      cur_y += row_h;

      if (_show_grid && cur_y <= abs_y + inner_h)
        _display.drawLine(abs_x, cur_y - 1, abs_x + inner_w - 1, cur_y - 1, _grid_color);
    }

    if (_show_grid && _cols > 1 && content_bottom > abs_y)
    {
      for (uint8_t c = 1; c < _cols; ++c)
        _display.drawLine(_col_x[c], abs_y, _col_x[c], content_bottom - 1, _grid_color);
    }
  }

  void Table::copyTo(IWidget* widget) const
  {
    IWidget::copyTo(widget);

    Table* clone = static_cast<Table*>(widget);
    clone->_headers = _headers;
    clone->_rows = _rows;
    clone->_col_weights = _col_weights;
    clone->_col_aligns = _col_aligns;
    clone->_col_x.assign(_cols, 0);
    clone->_col_w.assign(_cols, 0);
    clone->_font = _font;
    clone->_y_char_offset = _y_char_offset;
    clone->_char_hgt = _char_hgt;
    clone->_row_height = _row_height;
    clone->_first_row = _first_row;
    clone->_selected_row = _selected_row;
    clone->_text_color = _text_color;
    clone->_header_back_color = _header_back_color;
    clone->_header_text_color = _header_text_color;
    clone->_alt_row_back_color = _alt_row_back_color;
    clone->_grid_color = _grid_color;
    clone->_cols = _cols;
    clone->_text_size = _text_size;
    clone->_cell_padding = _cell_padding;
    clone->_show_header = _show_header;
    clone->_use_alt_row_color = _use_alt_row_color;
    clone->_show_grid = _show_grid;
    clone->_is_selectable = _is_selectable;
  }

  Table* Table::clone(uint16_t id) const
  {
    try
    {
      Table* clone = new Table(id);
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
