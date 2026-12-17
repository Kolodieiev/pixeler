#include "WidgetCreator.h"

#include "InputKeyboard.h"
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
  return InputKeyboard().createEditor(id, ukrainian, uppercase, symbols);
}

Keyboard* WidgetCreator::getStandardEnKeyboard(uint16_t id)
{
  return InputKeyboard().createDialog(id);
}

Keyboard* WidgetCreator::getCapsdEnKeyboard(uint16_t id)
{
  return InputKeyboard().createDialog(id, true);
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
