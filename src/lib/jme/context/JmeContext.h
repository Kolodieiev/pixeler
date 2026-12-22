#pragma once

#include "../Jme.h"
#include "../config/config.hpp"
#include "JmeInput.h"
#include "context/IContext.h"

namespace pixeler
{
  class JmeContext : public IContext
  {
  public:
    struct Config
    {
      uint16_t width{UI_WIDTH};
      uint16_t height{UI_HEIGHT};
      uint32_t heap_bytes{0};
      uint16_t frame_delay_ms{0};
      uint8_t volume{50};
      bool windows_1251{false};
    };

    /**
     * @brief Завантажує JAR і готує VM до першого тіку контексту.
     *
     * @param path Шлях до JAR у файловій системі Pixeler.
     * @param config Параметри VM.
     * @return true після підготовки сеансу, false у разі помилки запуску.
     */
    bool execJar(const char* path, const Config& config);

    /**
     * @brief Повертає повідомлення для батьківського контексту.
     *
     * @return Опис помилки або порожній рядок після штатного виходу.
     */
    const String& getMsg() const;

  protected:
    /**
     * @brief Виконує порцію байткоду між кадрами GUI.
     *
     * @return true для обробки вводу, false після закриття сеансу.
     */
    bool loop() override;

    /**
     * @brief Обробляє вихід і дозволяє Pixeler вивести лише завершений кадр.
     */
    void update() override;

  private:
    /** @brief Виводить завершений кадр до початку наступного малювання. */
    void presentFrame();

    Jme _vm;
    jme::JmeInput _keys;
    String _msg;
    unsigned long _stop_time{0};
    unsigned long _yield_time{0};
    unsigned long _last_present{0};
#if JME_PERF_LOG_ENABLED
    unsigned long _profile_start{0};
    unsigned long _frame_ready_time{0};
    uint32_t _profile_ticks{0};
    uint32_t _profile_vm_ms{0};
    uint32_t _profile_vm_max_ms{0};
    uint32_t _profile_frames{0};
    uint32_t _profile_frame_wait_ms{0};
    uint32_t _profile_flush_ms{0};
#endif
    jme::Machine::Status _status{jme::Machine::Status::IDLE};
    bool _frame_pending{false};
    bool _stopping{false};
  };
}  // namespace pixeler
