/**
 * @file ExtInput.h
 * @brief Реалізує двосторонню взаємодію в межах обробки користувацького вводу на допоміжному МК
 * @details Використовується в Input.h та не повинен бути використаний в іншому коді,
 * тому що це може призвести до неочікуваних результатів.
 */

#pragma once

#include <stdint.h>

#include "manager/CoprocessorManager.h"
#include "input_config.h"

#ifdef EXT_INPUT

namespace pixeler
{
  class ExtInput
  {
  public:
    ExtInput() = default;
    ~ExtInput();

    ExtInput(const ExtInput&) = delete;
    ExtInput& operator=(const ExtInput&) = delete;
    ExtInput(ExtInput&&) = delete;
    ExtInput& operator=(ExtInput&&) = delete;

    /**
     * @brief Ініціалізує буфер стану кнопок і встановлює з'єднання з допоміжним МК.
     *
     * @param buf_size Розмір буфера стану кнопок у байтах.
     */
    void init(uint8_t buf_size);

    /**
     * @brief Зчитує поточний стан кнопок із допоміжного МК.
     *
     */
    void update();

    /**
     * @brief Повертає стан кнопки за її бітовою позицією в буфері.
     *
     * @param btn_pos Позиція біта кнопки.
     * @return true - Якщо кнопка активна.
     * @return false - Інакше або якщо позиція виходить за межі буфера.
     */
    bool getBtnState(uint8_t btn_pos) const;

    /**
     * @brief Надсилає допоміжному МК команду на увімкнення кнопки.
     *
     * @param btn_pos Позиція біта кнопки.
     */
    void enableBtn(uint8_t btn_pos);

    /**
     * @brief Надсилає допоміжному МК команду на вимкнення кнопки.
     *
     * @param btn_pos Позиція біта кнопки.
     */
    void disableBtn(uint8_t btn_pos);

  private:
    uint8_t* _buttons_state{nullptr};
    uint8_t _buf_size{0};
  };
}  // namespace pixeler

#endif  // EXT_INPUT
