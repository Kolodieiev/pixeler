#pragma once

#include "config/config.hpp"

#if JME_ENABLED

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>

#include "Diagnostics.h"

namespace pixeler::jme
{
  struct ReleaseBuffer
  {
    /**
     * @brief Звільняє пам'ять, отриману через ps_malloc.
     *
     * @param data Адреса буфера.
     */
    void operator()(void* data) const
    {
      free(data);
    }
  };

  struct Resource
  {
    std::unique_ptr<uint8_t[], ReleaseBuffer> data;
    uint32_t size{0};
  };

  class JarArchive
  {
  public:
#if JME_DIAGNOSTICS_ENABLED
    /**
     * @brief Повертає лічильники явних виділень поточного сеансу.
     *
     * @return Лічильники, що існують протягом життя архіву.
     */
    Diagnostics::Allocations& allocationDiagnostics() const { return _allocations; }
#endif
    /**
     * @brief Завантажує JAR і перевіряє центральний каталог ZIP32.
     *
     * @param path Шлях у файловій системі Pixeler.
     * @return true у разі успіху, false за відсутності PSRAM або помилки відкриття.
     */
    bool open(const char* path);

    /**
     * @brief Видобуває ресурс у пам'ять і перевіряє CRC32.
     *
     * @param name Повний шлях усередині JAR без початкового слеша.
     * @param limit Граничний розмір розпакованих даних у байтах.
     * @return Ресурс із додатковим нульовим байтом або порожній буфер у разі помилки.
     */
    Resource read(const char* name, uint32_t limit) const;

    /**
     * @brief Читає атрибут головної секції маніфесту з урахуванням перенесень.
     *
     * @param key Назва без двокрапки.
     * @param[out] value Значення UTF-8 або порожній буфер для відсутнього ключа.
     * @return true після пошуку, false за помилки читання маніфесту.
     */
    bool property(std::string_view key, Resource& value) const;

  private:
#if JME_DIAGNOSTICS_ENABLED
    mutable Diagnostics::Allocations _allocations{};
#endif
    Resource _archive;
    uint32_t _directory{0};
    uint32_t _end{0};
  };
}  // namespace pixeler::jme

#endif  // JME_ENABLED
