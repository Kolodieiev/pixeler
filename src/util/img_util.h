#pragma once

#include "defines.h"

namespace pixeler
{
  /**
   * @brief Змінює розмір зображення методом найближчого сусіда без збереження пропорцій.
   *
   * @param src Пікселі RGB565, записані порядково без відступів.
   * @param src_w Ширина оригіналу в пікселях.
   * @param src_h Висота оригіналу в пікселях.
   * @param dst_w Потрібна ширина в пікселях.
   * @param dst_h Потрібна висота в пікселях.
   * @return Новий буфер RGB565 у PSRAM, який слід звільнити через free(), або nullptr у разі помилки.
   */
  uint16_t* resizeImage(const uint16_t* src,
                        uint16_t src_w,
                        uint16_t src_h,
                        uint16_t dst_w,
                        uint16_t dst_h);

  /**
   * @brief Вписує коло в центр оригіналу й масштабує його до заданого радіуса зі збереженням пропорцій.
   * Пікселі за межами кола заповнює кольором COLOR_TRANSPARENT.
   *
   * @param src Пікселі RGB565, записані порядково без відступів.
   * @param src_w Ширина оригіналу в пікселях.
   * @param src_h Висота оригіналу в пікселях.
   * @param radius Радіус вихідного кола в пікселях.
   * @return Квадратний буфер RGB565 у PSRAM зі стороною 2 * radius, який слід звільнити через free(),
   * або nullptr у разі помилки.
   */
  uint16_t* cropImageToCircle(const uint16_t* src,
                              uint16_t src_w,
                              uint16_t src_h,
                              uint16_t radius);

  /**
   * @brief Збільшує ділянку зображення навколо заданого пікселя методом найближчого сусіда.
   * Вибраний піксель потрапляє в точку (dst_w / 2, dst_h / 2). За межами оригіналу використовується COLOR_TRANSPARENT.
   *
   * @param src Пікселі RGB565, записані порядково без відступів.
   * @param src_w Ширина оригіналу в пікселях.
   * @param src_h Висота оригіналу в пікселях.
   * @param center_x Координата центра від лівого краю оригіналу, починаючи з нуля.
   * @param center_y Координата центра від верхнього краю оригіналу, починаючи з нуля.
   * @param dst_w Ширина вихідного кадру в пікселях.
   * @param dst_h Висота вихідного кадру в пікселях.
   * @param zoom Скінченний коефіцієнт збільшення від 1.0f (масштаб 1:1).
   * @return Новий буфер RGB565 у PSRAM, який слід звільнити через free(), або nullptr у разі помилки.
   */
  uint16_t* zoomImage(const uint16_t* src,
                      uint16_t src_w,
                      uint16_t src_h,
                      uint16_t center_x,
                      uint16_t center_y,
                      uint16_t dst_w,
                      uint16_t dst_h,
                      float zoom);
}  // namespace pixeler
