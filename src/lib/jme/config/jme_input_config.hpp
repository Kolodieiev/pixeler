#pragma once

#include "config.hpp"

#if JME_ENABLED

#include "input_config.h"

namespace pixeler::jme
{
  enum JmeKey : uint16_t
  {
    JME_KEY_NONE = 0,
    JME_KEY_0 = 1u << 0,
    JME_KEY_1 = 1u << 1,
    JME_KEY_2 = 1u << 2,
    JME_KEY_3 = 1u << 3,
    JME_KEY_4 = 1u << 4,
    JME_KEY_5 = 1u << 5,
    JME_KEY_6 = 1u << 6,
    JME_KEY_7 = 1u << 7,
    JME_KEY_8 = 1u << 8,
    JME_KEY_9 = 1u << 9,
    JME_KEY_STAR = 1u << 10,
    JME_KEY_HASH = 1u << 11,
    JME_KEY_SOFT_LEFT = 1u << 12,
    JME_KEY_SOFT_RIGHT = 1u << 13
  };

  struct JmeButtonBinding
  {
    BtnID button;
    uint16_t key;
    uint16_t modified_key;
  };

  struct JmeChordBinding
  {
    BtnID first_button;
    BtnID second_button;
    uint16_t result;
  };

  struct JmeTripleChordBinding
  {
    BtnID first_button;
    BtnID second_button;
    BtnID third_button;
    uint16_t result;
  };

  // Кнопка-модифікатор і вихід із гри при її тривалому утриманні без комбінації.
  static constexpr BtnID JME_MODIFIER_BUTTON = BTN_BACK;

  // Фізична кнопка, клавіша телефону, клавіша телефону разом із модифікатором.
  // Кожну фізичну кнопку вказуйте один раз; JME_KEY_NONE вимикає відповідну дію.
  static constexpr JmeButtonBinding JME_BUTTON_BINDINGS[] = {
      {BTN_OK, JME_KEY_5, JME_KEY_0},
      {BTN_LEFT, JME_KEY_4, JME_KEY_NONE},
      {BTN_RIGHT, JME_KEY_6, JME_KEY_NONE},
      {BTN_UP, JME_KEY_2, JME_KEY_NONE},
      {BTN_DOWN, JME_KEY_8, JME_KEY_NONE},
      {BTN_R_UP, JME_KEY_SOFT_LEFT, JME_KEY_STAR},
      {BTN_R_DOWN, JME_KEY_SOFT_RIGHT, JME_KEY_HASH},
  };

  // Пари фізичних кнопок із модифікатором і без нього; порядок визначає пріоритет.
  // Для вимкнення всіх комбінацій залиште {JME_MODIFIER_BUTTON, JME_MODIFIER_BUTTON, JME_KEY_NONE}.
  static constexpr JmeChordBinding JME_CHORD_BINDINGS[] = {
      {BTN_UP, BTN_LEFT, JME_KEY_1},
      {BTN_UP, BTN_RIGHT, JME_KEY_3},
      {BTN_DOWN, BTN_LEFT, JME_KEY_7},
      {BTN_DOWN, BTN_RIGHT, JME_KEY_9},
      {BTN_R_UP, BTN_R_DOWN, JME_KEY_0},
  };

  // Три кнопки без модифікатора; мають пріоритет над парами.
  // Для вимкнення залиште {JME_MODIFIER_BUTTON, JME_MODIFIER_BUTTON, JME_MODIFIER_BUTTON, JME_KEY_NONE}.
  static constexpr JmeTripleChordBinding JME_TRIPLE_CHORD_BINDINGS[] = {
      {JME_MODIFIER_BUTTON, JME_MODIFIER_BUTTON, JME_MODIFIER_BUTTON, JME_KEY_NONE},
  };
}  // namespace pixeler::jme

#endif  // JME_ENABLED
