#pragma once

#include <cstdint>

#define ENGINE3D_DIAGNOSTICS_ENABLED 0  // 1 — збирати профілювання часу, геометрії, тайлів та пам'яті; 0 — повністю виключити з компіляції.
#define ENGINE3D_IRAM_ENABLED 0         // 1 — розміщувати гарячі функції растеризатора в IRAM (ESP32); 0 — звичайна компіляція у Flash.
#ifndef ENGINE3D_DEMO_ENABLED
#define ENGINE3D_DEMO_ENABLED 0         // 1 — включати демо-сцену 3D у збірку та список ігор; 0 — повністю виключити з Flash.
#endif

#if ENGINE3D_IRAM_ENABLED && defined(ESP_PLATFORM)
#include <esp_attr.h>
#define ENGINE3D_IRAM_ATTR IRAM_ATTR
#else
#define ENGINE3D_IRAM_ATTR
#endif

namespace pixeler::config3d
{
  static constexpr uint16_t TILE_SIZE{32};               // Розмір квадратного тайла в пікселях (32x32 = 4 КБ SRAM під колір + Z).
  static constexpr uint16_t DEFAULT_TRIS_PSRAM{1536};    // Ліміт видимих трикутників на кадр за наявності PSRAM.
  static constexpr uint16_t DEFAULT_BINS_PSRAM{8192};    // Ліміт записів у тайлових списках за наявності PSRAM (<= 32767).
  static constexpr uint16_t DEFAULT_TRIS_SRAM{384};      // Ліміт видимих трикутників без PSRAM (бюджет ~64 КБ SRAM).
  static constexpr uint16_t DEFAULT_BINS_SRAM{2048};     // Ліміт записів біннінгу без PSRAM.
  static constexpr uint16_t MAX_ALLOWED_BINS{32767};     // Верхня межа індексів int16_t для списків тайлів.
  static constexpr uint16_t MAX_DEBUG_LINES{128};        // Максимум відлагоджувальних 3D-ліній на кадр.
  static constexpr uint8_t MAX_POINT_LIGHTS{4};          // Максимум динамічних точкових джерел світла на сцені.
  static constexpr uint8_t MAX_SHADOW_CASTERS{24};       // Максимум перешкод у радіусі джерел світла, що відкидають тінь.
  static constexpr uint8_t MAX_SOUND_SOURCES{8};         // Максимум просторових 3D-джерел звуку на сцені.
  static constexpr int32_t TEX_SPAN_SHIFT{3};            // Крок субдивізії перспективи текстур (1 << 3 = 8 пікселів на ділення).
  static constexpr uint32_t DIAGNOSTICS_PERIOD_MS{2000}; // Інтервал виводу звіту профілювання в журнал, мс.

  static_assert(TILE_SIZE >= 8 && TILE_SIZE <= 64, "Invalid 3D tile size");
  static_assert(DEFAULT_TRIS_PSRAM > 0 && DEFAULT_TRIS_SRAM > 0, "Invalid triangle pool size");
  static_assert(DEFAULT_BINS_PSRAM <= MAX_ALLOWED_BINS && DEFAULT_BINS_SRAM <= MAX_ALLOWED_BINS, "Invalid bin pool size");
  static_assert(TEX_SPAN_SHIFT >= 1 && TEX_SPAN_SHIFT <= 5, "Invalid texture span subdivision shift");
  static_assert(DIAGNOSTICS_PERIOD_MS >= 200, "Diagnostics report period too small");
}  // namespace pixeler::config3d
