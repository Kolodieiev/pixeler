#include "WidgetCreator.h"

#include "files/res/ico_folder.h"

Image* WidgetCreator::getFolderIcon()
{
  Image* image = new Image(1);
  image->setWidth(16);
  image->setHeight(16);
  image->setTransparent(true);
  image->setSrc(FOLDER_IMG);
  return image;
}

EmptyLayout* WidgetCreator::getEmptyLayout()
{
  EmptyLayout* layout = new EmptyLayout(1);
  layout->setBackColor(COLOR_MAIN_BACK);
  layout->setWidth(UI_WIDTH);
  layout->setHeight(UI_HEIGHT);
  return layout;
}

Label* WidgetCreator::getItemLabel(const String& text, const uint8_t* font_ptr, uint8_t text_size)
{
  Label* item = new Label(1);
  item->setTextColor(THEME_TEXT);
  item->setText(text);
  item->setFont(font_ptr);
  item->setTextSize(text_size);
  item->setGravity(IWidget::GRAVITY_CENTER);
  item->setHPadding(3);
  item->setAutoscrollInFocus(true);
  return item;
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
  menu->setHeight(UI_HEIGHT * 2 - 2);
  return menu;
}

Label* WidgetCreator::getStatusMsgLable(uint16_t id, const String& text, uint8_t text_size)
{
  Label* lbl = new Label(id);
  lbl->setTextColor(THEME_TEXT);
  lbl->setText(text);
  lbl->setTextSize(text_size);
  lbl->setAlign(IWidget::ALIGN_CENTER);
  lbl->setGravity(IWidget::GRAVITY_CENTER);
  lbl->setBackColor(COLOR_MAIN_BACK);
  lbl->setWidth(UI_WIDTH);
  lbl->setHeight(UI_HEIGHT);
  lbl->setAutoscroll(true);
  lbl->setFullAutoscroll(false);

  return lbl;
}

Keyboard* WidgetCreator::getEditorKeyboard(uint16_t id, bool ukrainian, bool uppercase, bool symbols)
{
  const char* rows[4];
  if (symbols)
  {
    rows[0] = "1234567890";
    rows[1] = "!@#$%^&*()";
    rows[2] = "-_=+[]{}\\|";
    rows[3] = ";:'\",.<>/?`~";
  }
  else if (ukrainian)
  {
    rows[0] = uppercase ? "ЙЦУКЕНГШЩЗХ" : "йцукенгшщзх";
    rows[1] = uppercase ? "ФІВАПРОЛДЖЄ" : "фівапролджє";
    rows[2] = uppercase ? "ЯЧСМИТЬБЮЇ" : "ячсмитьбюї";
    rows[3] = "1234567890";
  }
  else
  {
    rows[0] = uppercase ? "QWERTYUIOP" : "qwertyuiop";
    rows[1] = uppercase ? "ASDFGHJKL" : "asdfghjkl";
    rows[2] = uppercase ? "ZXCVBNM" : "zxcvbnm";
    rows[3] = "1234567890";
  }

  Keyboard* keyboard = new Keyboard(id);
  keyboard->setWidth(UI_WIDTH);
  keyboard->setHeight(100);
  keyboard->setPos(0, UI_HEIGHT - 100);
  keyboard->setBackColor(COLOR_MAIN_BACK);

  for (uint8_t row_index = 0; row_index < 5; ++row_index)
  {
    KeyboardRow* row = new KeyboardRow(row_index + 1);
    row->setHeight(19);
    row->setBtnHeight(17);
    keyboard->addWidget(row);

    const char* controls[] = {"LNG", "Aa", "SYM", "SP", "ENT", "<-", "TAB"};
    const char* text = row_index < 4 ? rows[row_index] : nullptr;
    uint16_t key_id = 1;
    while (row_index == 4 ? key_id <= 7 : *text != '\0')
    {
      String key_text;
      if (row_index == 4)
        key_text = controls[key_id - 1];
      else
      {
        const uint8_t len = (static_cast<uint8_t>(*text) & 0x80u) ? 2 : 1;
        for (uint8_t i = 0; i < len; ++i)
          key_text += *text++;
      }

      Label* key = new Label(key_id++);
      key->setText(key_text);
      key->setFont(font_6x12);
      key->setGravity(IWidget::GRAVITY_CENTER);
      key->setAlign(IWidget::ALIGN_CENTER);
      key->setFocusBorderColor(THEME_FOCUS_BORDER);
      key->setChangingBorder(true);
      key->setFocusBackColor(COLOR_FOCUS_BACK);
      key->setChangingBack(true);
      key->setTextColor(THEME_TEXT);
      key->setBackColor(COLOR_BTN_BACK);
      row->addWidget(key);
    }
  }

  return keyboard;
}

Keyboard* WidgetCreator::getStandardEnKeyboard(uint16_t id)
{
  Keyboard* _keyboard = new Keyboard(id);
  _keyboard->setWidth(UI_WIDTH);
  _keyboard->setHeight(UI_HEIGHT - 50 * 2);
  _keyboard->setPos(0, 50);
  _keyboard->setCornerRadius(5);

  KeyboardRow* row1 = new KeyboardRow(1);  // Цифри
  _keyboard->addWidget(row1);
  row1->setHeight(25);
  row1->setBtnHeight(23);
  //
  KeyboardRow* row2 = row1->clone(2);
  _keyboard->addWidget(row2);
  //
  KeyboardRow* row3 = row1->clone(3);
  _keyboard->addWidget(row3);
  //
  KeyboardRow* row4 = row1->clone(4);
  _keyboard->addWidget(row4);
  //
  KeyboardRow* row5 = row1->clone(5);  // Символи
  _keyboard->addWidget(row5);

  Label* q = new Label(ID_KBTN_Q);
  q->setText("q");
  q->setGravity(IWidget::GRAVITY_CENTER);
  q->setAlign(IWidget::ALIGN_CENTER);
  q->setFocusBorderColor(THEME_FOCUS_BORDER);
  q->setChangingBorder(true);
  q->setFocusBackColor(COLOR_FOCUS_BACK);
  q->setChangingBack(true);
  q->setTextColor(THEME_TEXT);
  q->setBackColor(COLOR_BTN_BACK);
  q->setCornerRadius(3);
  //
  Label* w = q->clone(ID_KBTN_W);
  w->setText("w");

  Label* e = q->clone(ID_KBTN_E);
  e->setText("e");

  Label* r = q->clone(ID_KBTN_R);
  r->setText("r");

  Label* t = q->clone(ID_KBTN_T);
  t->setText("t");

  Label* y = q->clone(ID_KBTN_Y);
  y->setText("y");

  Label* u = q->clone(ID_KBTN_U);
  u->setText("u");

  Label* i = q->clone(ID_KBTN_I);
  i->setText("i");

  Label* o = q->clone(ID_KBTN_O);
  o->setText("o");

  Label* p = q->clone(ID_KBTN_P);
  p->setText("p");

  Label* a = q->clone(ID_KBTN_A);
  a->setText("a");

  Label* s = q->clone(ID_KBTN_S);
  s->setText("s");

  Label* d = q->clone(ID_KBTN_D);
  d->setText("d");

  Label* f = q->clone(ID_KBTN_F);
  f->setText("f");

  Label* g = q->clone(ID_KBTN_G);
  g->setText("g");

  Label* h = q->clone(ID_KBTN_H);
  h->setText("h");

  Label* j = q->clone(ID_KBTN_J);
  j->setText("j");

  Label* k = q->clone(ID_KBTN_K);
  k->setText("k");

  Label* l = q->clone(ID_KBTN_L);
  l->setText("l");

  Label* z = q->clone(ID_KBTN_Z);
  z->setText("z");

  Label* x = q->clone(ID_KBTN_X);
  x->setText("x");

  Label* c = q->clone(ID_KBTN_C);
  c->setText("c");

  Label* v = q->clone(ID_KBTN_V);
  v->setText("v");

  Label* b = q->clone(ID_KBTN_B);
  b->setText("b");

  Label* n = q->clone(ID_KBTN_N);
  n->setText("n");

  Label* m = q->clone(ID_KBTN_M);
  m->setText("m");

  // -----

  Label* l0 = q->clone(ID_KBTN_0);
  l0->setText("0");

  Label* l1 = q->clone(ID_KBTN_1);
  l1->setText("1");

  Label* l2 = q->clone(ID_KBTN_2);
  l2->setText("2");

  Label* l3 = q->clone(ID_KBTN_3);
  l3->setText("3");

  Label* l4 = q->clone(ID_KBTN_4);
  l4->setText("4");

  Label* l5 = q->clone(ID_KBTN_5);
  l5->setText("5");

  Label* l6 = q->clone(ID_KBTN_6);
  l6->setText("6");

  Label* l7 = q->clone(ID_KBTN_7);
  l7->setText("7");

  Label* l8 = q->clone(ID_KBTN_8);
  l8->setText("8");

  Label* l9 = q->clone(ID_KBTN_9);
  l9->setText("9");

  //

  Label* l_dot = q->clone(ID_KBTN_DOT);
  l_dot->setText(".");

  Label* l_under = q->clone(ID_KBTN_UNDERLINE);
  l_under->setText("_");

  Label* l_hyp = q->clone(ID_KBTN_HYPHEN);
  l_hyp->setText("-");

  //
  row1->addWidget(l0);
  row1->addWidget(l1);
  row1->addWidget(l2);
  row1->addWidget(l3);
  row1->addWidget(l4);
  row1->addWidget(l5);
  row1->addWidget(l6);
  row1->addWidget(l7);
  row1->addWidget(l8);
  row1->addWidget(l9);
  //
  row2->addWidget(q);
  row2->addWidget(w);
  row2->addWidget(e);
  row2->addWidget(r);
  row2->addWidget(t);
  row2->addWidget(y);
  row2->addWidget(u);
  row2->addWidget(i);
  row2->addWidget(o);
  row2->addWidget(p);
  //
  row3->addWidget(a);
  row3->addWidget(s);
  row3->addWidget(d);
  row3->addWidget(f);
  row3->addWidget(g);
  row3->addWidget(h);
  row3->addWidget(j);
  row3->addWidget(k);
  row3->addWidget(l);
  //
  row4->addWidget(z);
  row4->addWidget(x);
  row4->addWidget(c);
  row4->addWidget(v);
  row4->addWidget(b);
  row4->addWidget(n);
  row4->addWidget(m);
  //
  row5->addWidget(l_dot);
  row5->addWidget(l_under);
  row5->addWidget(l_hyp);

  return _keyboard;
}

Keyboard* WidgetCreator::getCapsdEnKeyboard(uint16_t id)
{
  Keyboard* _keyboard = new Keyboard(id);
  _keyboard->setWidth(UI_WIDTH);
  _keyboard->setHeight(UI_HEIGHT - 50 * 2);
  _keyboard->setPos(0, 50);
  _keyboard->setCornerRadius(5);

  KeyboardRow* row1 = new KeyboardRow(1);  // Цифри
  _keyboard->addWidget(row1);
  row1->setHeight(25);
  row1->setBtnHeight(23);
  //
  KeyboardRow* row2 = row1->clone(2);
  _keyboard->addWidget(row2);
  //
  KeyboardRow* row3 = row1->clone(3);
  _keyboard->addWidget(row3);
  //
  KeyboardRow* row4 = row1->clone(4);
  _keyboard->addWidget(row4);
  //
  KeyboardRow* row5 = row1->clone(5);  // Символи
  _keyboard->addWidget(row5);

  Label* q = new Label(ID_KBTN_Q);
  q->setText("Q");
  q->setGravity(IWidget::GRAVITY_CENTER);
  q->setAlign(IWidget::ALIGN_CENTER);
  q->setFocusBorderColor(THEME_FOCUS_BORDER);
  q->setChangingBorder(true);
  q->setFocusBackColor(COLOR_FOCUS_BACK);
  q->setChangingBack(true);
  q->setTextColor(THEME_TEXT);
  q->setBackColor(COLOR_BTN_BACK);
  q->setCornerRadius(3);
  //
  Label* w = q->clone(ID_KBTN_W);
  w->setText("W");

  Label* e = q->clone(ID_KBTN_E);
  e->setText("E");

  Label* r = q->clone(ID_KBTN_R);
  r->setText("R");

  Label* t = q->clone(ID_KBTN_T);
  t->setText("T");

  Label* y = q->clone(ID_KBTN_Y);
  y->setText("Y");

  Label* u = q->clone(ID_KBTN_U);
  u->setText("U");

  Label* i = q->clone(ID_KBTN_I);
  i->setText("I");

  Label* o = q->clone(ID_KBTN_O);
  o->setText("O");

  Label* p = q->clone(ID_KBTN_P);
  p->setText("P");

  Label* a = q->clone(ID_KBTN_A);
  a->setText("A");

  Label* s = q->clone(ID_KBTN_S);
  s->setText("S");

  Label* d = q->clone(ID_KBTN_D);
  d->setText("D");

  Label* f = q->clone(ID_KBTN_F);
  f->setText("F");

  Label* g = q->clone(ID_KBTN_G);
  g->setText("G");

  Label* h = q->clone(ID_KBTN_H);
  h->setText("H");

  Label* j = q->clone(ID_KBTN_J);
  j->setText("J");

  Label* k = q->clone(ID_KBTN_K);
  k->setText("K");

  Label* l = q->clone(ID_KBTN_L);
  l->setText("L");

  Label* z = q->clone(ID_KBTN_Z);
  z->setText("Z");

  Label* x = q->clone(ID_KBTN_X);
  x->setText("X");

  Label* c = q->clone(ID_KBTN_C);
  c->setText("C");

  Label* v = q->clone(ID_KBTN_V);
  v->setText("V");

  Label* b = q->clone(ID_KBTN_B);
  b->setText("B");

  Label* n = q->clone(ID_KBTN_N);
  n->setText("N");

  Label* m = q->clone(ID_KBTN_M);
  m->setText("M");

  // -----

  Label* l0 = q->clone(ID_KBTN_0);
  l0->setText("0");

  Label* l1 = q->clone(ID_KBTN_1);
  l1->setText("1");

  Label* l2 = q->clone(ID_KBTN_2);
  l2->setText("2");

  Label* l3 = q->clone(ID_KBTN_3);
  l3->setText("3");

  Label* l4 = q->clone(ID_KBTN_4);
  l4->setText("4");

  Label* l5 = q->clone(ID_KBTN_5);
  l5->setText("5");

  Label* l6 = q->clone(ID_KBTN_6);
  l6->setText("6");

  Label* l7 = q->clone(ID_KBTN_7);
  l7->setText("7");

  Label* l8 = q->clone(ID_KBTN_8);
  l8->setText("8");

  Label* l9 = q->clone(ID_KBTN_9);
  l9->setText("9");

  //

  Label* l_dot = q->clone(ID_KBTN_DOT);
  l_dot->setText(".");

  Label* l_under = q->clone(ID_KBTN_UNDERLINE);
  l_under->setText("_");

  Label* l_hyp = q->clone(ID_KBTN_HYPHEN);
  l_hyp->setText("-");

  //
  row1->addWidget(l0);
  row1->addWidget(l1);
  row1->addWidget(l2);
  row1->addWidget(l3);
  row1->addWidget(l4);
  row1->addWidget(l5);
  row1->addWidget(l6);
  row1->addWidget(l7);
  row1->addWidget(l8);
  row1->addWidget(l9);
  //
  row2->addWidget(q);
  row2->addWidget(w);
  row2->addWidget(e);
  row2->addWidget(r);
  row2->addWidget(t);
  row2->addWidget(y);
  row2->addWidget(u);
  row2->addWidget(i);
  row2->addWidget(o);
  row2->addWidget(p);
  //
  row3->addWidget(a);
  row3->addWidget(s);
  row3->addWidget(d);
  row3->addWidget(f);
  row3->addWidget(g);
  row3->addWidget(h);
  row3->addWidget(j);
  row3->addWidget(k);
  row3->addWidget(l);
  //
  row4->addWidget(z);
  row4->addWidget(x);
  row4->addWidget(c);
  row4->addWidget(v);
  row4->addWidget(b);
  row4->addWidget(n);
  row4->addWidget(m);
  //
  row5->addWidget(l_dot);
  row5->addWidget(l_under);
  row5->addWidget(l_hyp);

  return _keyboard;
}

Label* WidgetCreator::getWindowHeader(uint16_t id, const String& text)
{
  Label* header_lbl = new Label(id);
  header_lbl->setText(text);
  header_lbl->setWidth(UI_WIDTH);
  header_lbl->setBackColor(COLOR_MAIN_BACK);
  header_lbl->setTextColor(THEME_TEXT);
  header_lbl->setAlign(IWidget::ALIGN_CENTER);
  header_lbl->setGravity(IWidget::GRAVITY_CENTER);

  return header_lbl;
}

FixedMenu* WidgetCreator::getContextMenu(uint16_t id)
{
  FixedMenu* context_menu = new FixedMenu(id);
  context_menu->setItemHeight(24);
  context_menu->setWidth((float)UI_WIDTH / 2);
  context_menu->setBackColor(COLOR_MAIN_BACK);
  context_menu->setBorderColor(THEME_CONTEXT_BORDER);
  context_menu->setBorder(true);
  context_menu->setLooped(true);

  return context_menu;
}
