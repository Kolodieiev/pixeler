#pragma once

#include <array>
#include <stdint.h>

inline constexpr auto ICO_JAR = [] {
  constexpr uint16_t palette[] = {0xF81F, 0x9493, 0x2126, 0xA7F4, 0xFFFF, 0xFBE5};
  constexpr char rows[][17] = {
      "0000111111110000",
      "0001222442221000",
      "0001233333321000",
      "0001233233321000",
      "0001232223321000",
      "0001233235321000",
      "0001233333321000",
      "0001222222221000",
      "0001244225521000",
      "0001222222221000",
      "0001242442421000",
      "0001242442421000",
      "0001242442421000",
      "0001242442421000",
      "0001222222221000",
      "0000111111110000"};
  std::array<uint16_t, 256> pixels{};
  for (unsigned i = 0; i < pixels.size(); ++i)
    pixels[i] = palette[rows[i / 16][i % 16] - '0'];

  return pixels;
}();

inline constexpr auto ICO_JME = [] {
  std::array<uint16_t, 1024> pixels{};
  for (unsigned i = 0; i < pixels.size(); ++i)
    pixels[i] = ICO_JAR[(i / 64) * 16 + (i % 32) / 2];

  return pixels;
}();
