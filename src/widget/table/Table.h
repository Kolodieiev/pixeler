/**
 * @file Table.h
 * @brief Легкий віджет таблиці та списку «Параметр — Значення».
 * @details Відображає структуровані дані у кілька колонок з опціональним заголовком,
 * прокручуванням, виділенням рядка, сіткою, чергуванням кольору рядків і вирівнюванням колонок.
 */

#pragma once

#include <vector>

#include "../IWidget.h"

namespace pixeler
{
  class Table final : public IWidget
  {
  public:
    explicit Table(uint16_t widget_ID);
    virtual ~Table() override = default;

    /**
     * @brief Викликає процедуру малювання віджета на дисплей.
     * Якщо віджет не було змінено, автоматично пропускає перемальовування.
     */
    virtual void onDraw() override;

    /**
     * @brief Повертає вказівник на глибоку копію віджета.
     *
     * @param id Ідентифікатор, який буде присвоєно новому віджету.
     * @return Table*
     */
    virtual Table* clone(uint16_t id) const override;

    /**
     * @brief Повертає ідентифікатор типу.
     * Використовується в системі приведення типу.
     *
     * @return constexpr TypeID
     */
    static constexpr TypeID getTypeID()
    {
      return TypeID::TYPE_TABLE;
    }

    /**
     * @brief Встановлює кількість колонок таблиці (очищує попередні рядки).
     *
     * @param cols Кількість колонок (>= 1).
     */
    void setColumns(uint8_t cols);

    /**
     * @brief Повертає кількість колонок таблиці.
     *
     * @return uint8_t
     */
    uint8_t getColumns() const;

    /**
     * @brief Встановлює відносну вагу ширини колонки.
     *
     * @param col Індекс колонки.
     * @param weight Вага колонки (>= 1).
     */
    void setColumnWeight(uint8_t col, uint8_t weight);

    /**
     * @brief Встановлює горизонтальне вирівнювання тексту в колонці.
     *
     * @param col Індекс колонки.
     * @param align ALIGN_START, ALIGN_CENTER або ALIGN_END.
     */
    void setColumnAlign(uint8_t col, Alignment align);

    /**
     * @brief Встановлює текст заголовка для вказаної колонки та автоматично вмикає рядок заголовка.
     *
     * @param col Індекс колонки.
     * @param text Текст заголовка.
     */
    void setHeader(uint8_t col, const String& text);

    /**
     * @brief Вмикає або вимикає відображення рядка заголовка.
     *
     * @param state true - показувати заголовок, false - приховати.
     */
    void setShowHeader(bool state);

    /**
     * @brief Додає рядок із довільною кількістю комірок.
     *
     * @param cells Вектор значень комірок.
     */
    void addRow(const std::vector<String>& cells);

    /**
     * @brief Додає двоколонковий рядок «Параметр — Значення».
     *
     * @param key Текст першої колонки.
     * @param value Текст другої колонки.
     */
    void addRow(const String& key, const String& value);

    /**
     * @brief Оновлює текст вказаної комірки.
     *
     * @param row Індекс рядка.
     * @param col Індекс колонки.
     * @param text Новий текст комірки.
     */
    void setCell(uint16_t row, uint8_t col, const String& text);

    /**
     * @brief Повертає текст вказаної комірки.
     *
     * @param row Індекс рядка.
     * @param col Індекс колонки.
     * @return const String& Текст комірки або порожній рядок, якщо індекси поза межами.
     */
    const String& getCell(uint16_t row, uint8_t col) const;

    /**
     * @brief Видаляє всі рядки даних (зберігаючи конфігурацію колонок та заголовки).
     */
    void clearRows();

    /**
     * @brief Повертає кількість рядків даних у таблиці.
     *
     * @return uint16_t
     */
    uint16_t getRowCount() const;

    /**
     * @brief Повертає кількість рядків даних, що вміщуються у видимій області таблиці.
     *
     * @return uint16_t
     */
    uint16_t getVisibleRows() const;

    /**
     * @brief Прокручує таблицю на один рядок угору.
     *
     * @return true - якщо прокручування відбулося, false - якщо вже на початку.
     */
    bool scrollUp();

    /**
     * @brief Прокручує таблицю на один рядок униз.
     *
     * @return true - якщо прокручування відбулося, false - якщо вже в кінці.
     */
    bool scrollDown();

    /**
     * @brief Вмикає або вимикає режим виділення активного рядка.
     *
     * @param state true - виділяти активний рядок, false - режим лише перегляду.
     */
    void setSelectable(bool state);

    /**
     * @brief Переміщує виділення на попередній рядок (з автоматичним прокручуванням).
     *
     * @return true - якщо виділення змінено, false - інакше.
     */
    bool focusUp();

    /**
     * @brief Переміщує виділення на наступний рядок (з автоматичним прокручуванням).
     *
     * @return true - якщо виділення змінено, false - інакше.
     */
    bool focusDown();

    /**
     * @brief Повертає індекс поточного виділеного рядка.
     *
     * @return uint16_t
     */
    uint16_t getSelectedRow() const;

    /**
     * @brief Встановлює індекс виділеного рядка та прокручує таблицю до нього.
     *
     * @param row Індекс рядка.
     */
    void setSelectedRow(uint16_t row);

    /**
     * @brief Встановлює шрифт тексту таблиці.
     *
     * @param font Вказівник на шрифт.
     */
    void setFont(const uint8_t* font);

    /**
     * @brief Встановлює масштаб тексту таблиці.
     *
     * @param size Масштаб тексту (від 1 до 7).
     */
    void setTextSize(uint8_t size);

    /**
     * @brief Встановлює колір тексту рядків даних.
     *
     * @param color Колір у форматі RGB565.
     */
    void setTextColor(uint16_t color);

    /**
     * @brief Встановлює колір фону рядка заголовка.
     *
     * @param color Колір у форматі RGB565.
     */
    void setHeaderBackColor(uint16_t color);

    /**
     * @brief Встановлює колір тексту рядка заголовка.
     *
     * @param color Колір у форматі RGB565.
     */
    void setHeaderTextColor(uint16_t color);

    /**
     * @brief Встановлює колір фону парних рядків (зебра).
     *
     * @param color Колір у форматі RGB565.
     */
    void setAltRowBackColor(uint16_t color);

    /**
     * @brief Вмикає або вимикає чергування кольору фону рядків.
     *
     * @param state true - увімкнути чергування, false - однотонний фон.
     */
    void setUseAltRowColor(bool state);

    /**
     * @brief Встановлює колір ліній сітки таблиці.
     *
     * @param color Колір у форматі RGB565.
     */
    void setGridColor(uint16_t color);

    /**
     * @brief Вмикає або вимикає відображення ліній сітки таблиці.
     *
     * @param state true - малювати сітку, false - без сітки.
     */
    void setShowGrid(bool state);

    /**
     * @brief Встановлює фіксовану висоту рядка (0 - автоматично за висотою шрифту).
     *
     * @param height Висота рядка в пікселях.
     */
    void setRowHeight(uint16_t height);

    /**
     * @brief Встановлює горизонтальний відступ тексту всередині комірок.
     *
     * @param padding Відступ у пікселях.
     */
    void setCellPadding(uint8_t padding);

  protected:
    /**
     * @brief Копіює поля до іншого віджета.
     *
     * @param widget Цільовий віджет.
     */
    virtual void copyTo(IWidget* widget) const override;

  private:
    using IWidget::setCornerRadius;

    void updateFontMetrics();
    bool updateColumnLayout(uint16_t abs_x, uint16_t inner_w);
    uint16_t getEffectiveRowHeight() const;
    void drawCellText(const String& text, uint16_t x, uint16_t y, uint16_t w, uint16_t h, Alignment align, uint16_t color) const;

    std::vector<String> _headers;
    std::vector<std::vector<String>> _rows;
    std::vector<uint8_t> _col_weights;
    std::vector<Alignment> _col_aligns;
    std::vector<uint16_t> _col_x;
    std::vector<uint16_t> _col_w;
    const uint8_t* _font{font_unifont};

    int16_t _y_char_offset{0};
    uint16_t _char_hgt{0};
    uint16_t _row_height{0};
    uint16_t _first_row{0};
    uint16_t _selected_row{0};
    uint16_t _text_color{COLOR_WHITE};
    uint16_t _header_back_color{COLOR_DARKCYAN};
    uint16_t _header_text_color{COLOR_WHITE};
    uint16_t _alt_row_back_color{COLOR_NAVY};
    uint16_t _grid_color{COLOR_GREY};

    uint8_t _cols{2};
    uint8_t _text_size{1};
    uint8_t _cell_padding{4};
    bool _show_header{false};
    bool _use_alt_row_color{false};
    bool _show_grid{true};
    bool _is_selectable{false};
  };
}  // namespace pixeler
