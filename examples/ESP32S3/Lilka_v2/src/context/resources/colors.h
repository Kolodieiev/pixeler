// http://www.barth-dev.de/online/rgb565-color-picker/

#pragma once
#include <stdint.h>

static constexpr uint16_t COLOR_FOCUS_BACK = 0x39E7;      // Фон вибраного пункту меню чи клавіші.
static constexpr uint16_t COLOR_MAIN_BACK = 0x0000;       // Основний фон екранів.
static constexpr uint16_t COLOR_NAV_PANEL_BACK = 0x0109;  // Фон навігаційної панелі.
static constexpr uint16_t COLOR_BTN_BACK = 0x3186;        // Фон клавіш екранної клавіатури.
static constexpr uint16_t COLOR_MENU_ITEM = 0x0000;       // Фон пунктів і списків меню.

// Спільні кольори інтерфейсу у форматі RGB565.
static constexpr uint16_t THEME_TEXT = 0xFFFF;              // Звичайний текст.
static constexpr uint16_t THEME_TEXT_ACCENT = 0xFDA0;       // Виділений текст і редаговані значення.
static constexpr uint16_t THEME_FOCUS_BORDER = 0x05FF;      // Рамка вибраного пункту меню чи клавіші.
static constexpr uint16_t THEME_CONTEXT_BORDER = 0xFDA0;    // Рамка контекстних меню.
static constexpr uint16_t THEME_INPUT_BACK = 0xFFFF;        // Фон поля введення.
static constexpr uint16_t THEME_INPUT_TEXT = 0x0000;        // Текст поля введення.
static constexpr uint16_t THEME_INPUT_HINT = 0x630C;        // Підказка порожнього поля введення.
static constexpr uint16_t THEME_PROGRESS_BACK = 0x0000;     // Фон індикаторів прогресу.
static constexpr uint16_t THEME_PROGRESS_FILL = 0xFDA0;     // Заповнення індикаторів прогресу.
static constexpr uint16_t THEME_PROGRESS_BORDER = 0xFFFF;   // Рамка індикаторів прогресу.
static constexpr uint16_t THEME_NOTICE_BACK = 0x0109;       // Фон повідомлень і довідкових вікон.
static constexpr uint16_t THEME_SUCCESS = 0x07E0;           // Успішний стан.
static constexpr uint16_t THEME_STATUS_ACTIVE = 0x07E0;     // Активний індикатор стану.
static constexpr uint16_t THEME_ERROR = 0xF800;             // Помилка або негативний стан.
static constexpr uint16_t THEME_READER_BACK = 0x0000;       // Фон сторінки та прогресу читання.
static constexpr uint16_t THEME_CHESS_BOARD_BACK = 0xAD55;  // Фон шахівниці та повідомлення гри.
static constexpr uint16_t THEME_CHESS_MOVE = 0x07E0;        // Дозволений хід.
static constexpr uint16_t THEME_CHESS_CURSOR = 0xF800;      // Поточна клітинка.
static constexpr uint16_t THEME_SPECTRUM_START = 0x07FF;    // Початковий колір спектра.
static constexpr uint16_t THEME_SPECTRUM_END = 0xF81F;      // Кінцевий колір спектра.
static constexpr uint16_t THEME_PALETTE_CONTRAST = 0xBDF7;  // Фон темного зразка кольору в редакторі.
static constexpr uint16_t THEME_MENU_ICON = 0xFA60;         // Іконки головного меню.
static constexpr uint16_t THEME_PLAYER_ICON = 0xFFFF;       // Іконки плеєра.
static constexpr uint16_t THEME_FILE_AUDIO_ICON = 0xFDA0;   // Аудіофайли.
static constexpr uint16_t THEME_FILE_IMAGE_ICON = 0x05FF;   // Зображення.
static constexpr uint16_t THEME_FILE_TEXT_ICON = 0xC39F;    // Текстові файли.
static constexpr uint16_t THEME_SCROLLBAR_SLIDER = 0xFFFF;  // Повзунок смуги прокрутки.
static constexpr uint16_t THEME_TOGGLE_LEVER = 0xFFFF;      // Важіль перемикача.
static constexpr uint16_t THEME_TOGGLE_ON = 0x07E0;         // Увімкнений перемикач.
static constexpr uint16_t THEME_TOGGLE_OFF = 0xF800;        // Вимкнений перемикач.

// Кольори панелей і станів синтезатора.
static constexpr uint16_t COLOR_PANEL_DARK = 0x18E3;        // Фон інформаційних панелей.
static constexpr uint16_t COLOR_ACCENT_CYAN = 0x07FF;       // Параметри осцилятора та секвенсора.
static constexpr uint16_t COLOR_ACCENT_AMBER = 0xFD20;      // Темп, ноти та доріжки.
static constexpr uint16_t COLOR_ACCENT_REC = 0xF800;        // Індикатор запису.
static constexpr uint16_t COLOR_ACCENT_PLAY = 0x07E0;       // Індикатор відтворення.
static constexpr uint16_t COLOR_TEXT_DIM = 0xAD55;          // Другорядні підказки.
static constexpr uint16_t THEME_SYNTH_DIM = 0xD69A;         // Другорядні параметри й зупинений прогрес синтезатора.
static constexpr uint16_t THEME_BATTERY_CURRENT = 0x001F;   // Індикатор струму.
static constexpr uint16_t THEME_BATTERY_CAPACITY = 0x7800;  // Індикатор ємності.
static constexpr uint16_t THEME_BATTERY_TIME = 0x03E0;      // Індикатор часу заряджання.
static constexpr uint16_t THEME_BATTERY_LIMIT = 0xD69A;     // Індикатори межі напруги та вентилятора.
static constexpr uint16_t THEME_CHESS_WHITE_TEXT = 0xFFFF;  // Позначення білих фігур.
static constexpr uint16_t THEME_CHESS_BLACK_TEXT = 0x0000;  // Позначення чорних фігур.

// Налаштування кольорів підсвітки в текстовому редакторі за замовченням.
static constexpr uint16_t THEME_EDITOR_LINE_TEXT = 0x5DFF;      // Номери рядків.
static constexpr uint16_t THEME_EDITOR_LINE_BACK = 0x0000;       // Фон номерів рядків.
static constexpr uint16_t THEME_EDITOR_LINE_BORDER = 0x05FF;     // Межа номерів рядків.
static constexpr uint16_t THEME_EDITOR_KEYWORD = 0xC39F;         // Ключові слова Lua.
static constexpr uint16_t THEME_EDITOR_FUNCTION = 0x05FF;        // Функції Lua.
static constexpr uint16_t THEME_EDITOR_STRING = 0xFDA0;          // Рядки Lua.
static constexpr uint16_t THEME_EDITOR_COMMENT = 0x7BEF;         // Коментарі Lua.
static constexpr uint16_t THEME_EDITOR_HINT = 0x8410;            // Підказка текстового редактора.
static constexpr uint16_t THEME_EDITOR_SELECTION_BACK = 0x033F;  // Фон виділеного тексту.
static constexpr uint16_t THEME_EDITOR_SELECTION_TEXT = 0xFFFF;  // Виділений текст.

// Палітра редактора RGB565: значення відповідають назвам у меню вибору.
static constexpr uint16_t EDITOR_PALETTE_BLACK = 0x0000;
static constexpr uint16_t EDITOR_PALETTE_WHITE = 0xFFFF;
static constexpr uint16_t EDITOR_PALETTE_GREY = 0xBDF7;
static constexpr uint16_t EDITOR_PALETTE_RED = 0xF800;
static constexpr uint16_t EDITOR_PALETTE_PINK = 0xFC18;
static constexpr uint16_t EDITOR_PALETTE_ORANGE = 0xFD20;
static constexpr uint16_t EDITOR_PALETTE_YELLOW = 0xFFE0;
static constexpr uint16_t EDITOR_PALETTE_GREEN = 0x07E0;
static constexpr uint16_t EDITOR_PALETTE_LIGHT_GREEN = 0xAFE5;
static constexpr uint16_t EDITOR_PALETTE_CYAN = 0x07FF;
static constexpr uint16_t EDITOR_PALETTE_LIGHT_BLUE = 0x5DFF;
static constexpr uint16_t EDITOR_PALETTE_BLUE = 0x001F;
static constexpr uint16_t EDITOR_PALETTE_PURPLE = 0xA81F;
static constexpr uint16_t EDITOR_PALETTE_GOLD = 0xC3E0;
static constexpr uint16_t EDITOR_PALETTE_AZURE = 0x05FF;
static constexpr uint16_t EDITOR_PALETTE_DARK_GREY = 0x7BEF;
