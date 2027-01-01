#include "WidgetCreator.h"

#include "KeyboardAdapter.h"
#include "files/res/ico_folder.h"

static constexpr uint16_t DEFAULT_WIDGET_ID = 1;
static constexpr uint16_t FOLDER_ICON_SIZE = 16;
static constexpr uint8_t ITEM_TEXT_PADDING = 3;
static constexpr uint16_t DYNAMIC_MENU_HEIGHT = UI_HEIGHT * 2 - 2;
static constexpr uint16_t CONTEXT_MENU_WIDTH = UI_WIDTH / 2;
static constexpr uint16_t CONTEXT_ITEM_HEIGHT = 24;

Image* WidgetCreator::getFolderIcon()
{
  Image* image = new Image(DEFAULT_WIDGET_ID);
  image->setWidth(FOLDER_ICON_SIZE);
  image->setHeight(FOLDER_ICON_SIZE);
  image->setTransparent(true);
  image->setSrc(FOLDER_IMG);
  return image;
}

EmptyLayout* WidgetCreator::getEmptyLayout()
{
  EmptyLayout* layout = new EmptyLayout(DEFAULT_WIDGET_ID);
  layout->setBackColor(COLOR_MAIN_BACK);
  layout->setWidth(UI_WIDTH);
  layout->setHeight(UI_HEIGHT);
  return layout;
}

Label* WidgetCreator::getItemLabel(const String& text, const uint8_t* font_ptr, uint8_t text_size)
{
  Label* label = new Label(DEFAULT_WIDGET_ID);
  label->setTextColor(THEME_TEXT);
  label->setText(text);
  label->setFont(font_ptr);
  label->setTextSize(text_size);
  label->setGravity(IWidget::GRAVITY_CENTER);
  label->setHPadding(ITEM_TEXT_PADDING);
  label->setAutoscrollInFocus(true);
  return label;
}

MenuItem* WidgetCreator::getMenuItem(uint16_t id)
{
  MenuItem* item = new MenuItem(id);
  item->setFocusBorderColor(THEME_FOCUS_BORDER);
  item->setFocusBackColor(COLOR_FOCUS_BACK);
  item->setBackColor(COLOR_MENU_ITEM);
  item->setChangingBorder(true);
  item->setChangingBack(true);
  return item;
}

DynamicMenu* WidgetCreator::getDynamicMenu(uint16_t id)
{
  DynamicMenu* menu = new DynamicMenu(id);
  menu->setBackColor(COLOR_MAIN_BACK);
  menu->setWidth(UI_WIDTH);
  menu->setHeight(DYNAMIC_MENU_HEIGHT);
  return menu;
}

Label* WidgetCreator::getStatusMsgLable(uint16_t id, const String& text, uint8_t text_size)
{
  Label* label = getWindowHeader(id, text);
  label->setTextSize(text_size);
  label->setHeight(UI_HEIGHT);
  label->setAutoscroll(true);
  label->setFullAutoscroll(false);
  return label;
}

Keyboard* WidgetCreator::getEditorKeyboard(uint16_t id, bool ukrainian, bool uppercase, bool symbols)
{
  return KeyboardAdapter().createEditor(id, ukrainian, uppercase, symbols);
}

Keyboard* WidgetCreator::getStandardEnKeyboard(uint16_t id)
{
  return KeyboardAdapter().createDialog(id);
}

Keyboard* WidgetCreator::getCapsdEnKeyboard(uint16_t id)
{
  return KeyboardAdapter().createDialog(id, true);
}

Label* WidgetCreator::getWindowHeader(uint16_t id, const String& text)
{
  Label* label = new Label(id);
  label->setText(text);
  label->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  label->setPos(DISPLAY_CUTOUT, 0);
  label->setBackColor(COLOR_MAIN_BACK);
  label->setTextColor(THEME_TEXT);
  label->setAlign(IWidget::ALIGN_CENTER);
  label->setGravity(IWidget::GRAVITY_CENTER);
  return label;
}

FixedMenu* WidgetCreator::getContextMenu(uint16_t id)
{
  FixedMenu* menu = new FixedMenu(id);
  menu->setItemHeight(CONTEXT_ITEM_HEIGHT);
  menu->setWidth(CONTEXT_MENU_WIDTH);
  menu->setBackColor(COLOR_MAIN_BACK);
  menu->setBorderColor(THEME_CONTEXT_BORDER);
  menu->setBorder(true);
  menu->setLooped(true);
  return menu;
}

EmptyLayout* WidgetCreator::createStatusCardLayout(const char* title, const char* status, const char* subtitle, const char* hint,
                                                   uint16_t accent_color, StatusCardWidgets* out)
{
  static constexpr uint16_t CARD_MARGIN = 14;
  static constexpr uint16_t CARD_HEIGHT = 64;
  static constexpr uint8_t CARD_TOP_GAP = 10;
  static constexpr uint8_t CARD_RADIUS = 12;
  static constexpr uint8_t CARD_H_PADDING = 10;
  static constexpr uint8_t HEADER_PADDING = 8;
  static constexpr uint8_t SUB_GAP = 8;
  static constexpr uint8_t HINT_PADDING = 6;
  static constexpr uint8_t UI_GAP = 2;

  EmptyLayout* layout = getEmptyLayout();

  Label* header = getWindowHeader(1, title);
  header->setFont(font_10x20);
  header->setBackColor(THEME_NOTICE_BACK);
  header->setBorderColor(THEME_CONTEXT_BORDER);
  header->setBorder(true);
  header->setPos(DISPLAY_CUTOUT, DISPLAY_PADDING);
  header->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  header->setHeight(header->getCharHgt() + HEADER_PADDING);
  layout->addWidget(header);

  Label* hint_lbl = getWindowHeader(2, hint);
  hint_lbl->setFont(font_6x12);
  const uint16_t hint_height = hint_lbl->getCharHgt() + HINT_PADDING;
  hint_lbl->setWidth(UI_WIDTH - DISPLAY_CUTOUT * 2);
  hint_lbl->setHeight(hint_height);
  hint_lbl->setPos(DISPLAY_CUTOUT, UI_HEIGHT - hint_height - UI_GAP);
  layout->addWidget(hint_lbl);

  Label* status_lbl = new Label(3);
  status_lbl->setFont(font_9x15);
  status_lbl->setText(status);
  status_lbl->setTextColor(accent_color == THEME_CONTEXT_BORDER ? THEME_TEXT : accent_color);
  status_lbl->setBackColor(THEME_NOTICE_BACK);
  status_lbl->setBorderColor(accent_color);
  status_lbl->setBorder(true);
  status_lbl->setCornerRadius(CARD_RADIUS);
  status_lbl->setAlign(IWidget::ALIGN_CENTER);
  status_lbl->setGravity(IWidget::GRAVITY_CENTER);
  status_lbl->setHPadding(CARD_H_PADDING);
  status_lbl->setMultiline(true);
  status_lbl->setWidth(UI_WIDTH - 2 * CARD_MARGIN);
  status_lbl->setHeight(CARD_HEIGHT);
  status_lbl->setPos(CARD_MARGIN, header->getBottomYPos() + CARD_TOP_GAP);
  layout->addWidget(status_lbl);

  Label* sub_lbl = getWindowHeader(4, subtitle);
  sub_lbl->setFont(font_6x12);
  sub_lbl->setTextColor(THEME_TEXT_ACCENT);
  sub_lbl->setGravity(IWidget::GRAVITY_TOP);
  sub_lbl->setHPadding(CARD_H_PADDING);
  sub_lbl->setMultiline(true);
  const uint16_t sub_y = status_lbl->getBottomYPos() + SUB_GAP;
  sub_lbl->setPos(DISPLAY_CUTOUT, sub_y);
  sub_lbl->setHeight(hint_lbl->getYPos() - sub_y - UI_GAP);
  layout->addWidget(sub_lbl);

  if (out)
  {
    out->header = header;
    out->status = status_lbl;
    out->subtitle = sub_lbl;
    out->hint = hint_lbl;
  }

  return layout;
}

EmptyLayout* WidgetCreator::createNoSdCardLayout(const char* title, StatusCardWidgets* out)
{
  return createStatusCardLayout(
      title,
      STR_SD_ERR,
      "Вставте SD-карту або\nпідключіть зовнішній\nUSB-накопичувач.",
      "OK - USB-диск  |  BACK - вихід",
      THEME_ERROR,
      out);
}

EmptyLayout* WidgetCreator::createUsbWaitLayout(StatusCardWidgets* out)
{
  return createStatusCardLayout(
      "USB-диск",
      "Підключіть накопичувач",
      "Вставте USB-флешку або\nкардрідер у порт USB",
      "BACK - скасувати",
      THEME_CONTEXT_BORDER,
      out);
}
