#pragma once

#include "defines.h"

namespace pixeler
{
  /**
   * @brief Обрізає розширення файлу в рядку.
   *
   * @param filename Рядок, в якому потрібно видалити розширення.
   */
  void rmFilenameExt(String& filename);

  /**
   * @brief Перевіряє початок рядка.
   *
   * @param base Рядок для перевірки.
   * @param str Шуканий префікс.
   * @param case_insensitive Ігнорувати регістр символів.
   * @return true, якщо префікс збігається, інакше false.
   */
  bool startsWith(const char* base, const char* str, bool case_insensitive = false);

  /**
   * @brief Перевіряє закінчення рядка.
   *
   * @param base Рядок для перевірки.
   * @param suffix Шуканий суфікс.
   * @param case_insensitive Ігнорувати регістр символів.
   * @return true, якщо непорожній суфікс збігається, інакше false.
   */
  bool endsWith(const char* base, const char* suffix, bool case_insensitive = false);

  bool isEmptyStr(const char* str);
  void trim(char* str);
  void strlower(char* str);
  int indexOf(const char* base, const char* str, int startIndex = 0);
  int indexOf(const char* base, char ch, int startIndex = 0);
  int lastIndexOf(const char* haystack, const char* needle);
  int lastIndexOf(const char* haystack, const char needle);
}  // namespace pixeler
