#include "Audio.h"

static constexpr char HEX_DIGITS[] = "0123456789ABCDEF";

typedef struct
{
  const char* name;
  uint32_t codepoint;
} EntityMap;

static const EntityMap entities[] = {
    {"amp", 0x0026},     // &
    {"lt", 0x003C},      // <
    {"gt", 0x003E},      // >
    {"quot", 0x0022},    // "
    {"apos", 0x0027},    // '
    {"nbsp", 0x00A0},    // non-breaking space
    {"euro", 0x20AC},    // €
    {"copy", 0x00A9},    // ©
    {"reg", 0x00AE},     // ®
    {"trade", 0x2122},   // ™
    {"hellip", 0x2026},  // …
    {"ndash", 0x2013},   // –
    {"mdash", 0x2014},   // —
    {"sect", 0x00A7},    // §
    {"para", 0x00B6}     // ¶
};

int Audio::specialIndexOf(const uint8_t* base, const char* str, int baselen, bool exact)
{
  const size_t length = strlen(str) + (exact ? 1 : 0);
  if (baselen < 0 || length > static_cast<size_t>(baselen))
    return -1;
  if (length == 0)
    return 0;

  const uint8_t first = static_cast<uint8_t>(str[0]);
  const size_t last = static_cast<size_t>(baselen) - length;
  for (size_t i = 0; i <= last; ++i)
    if (base[i] == first && memcmp(base + i, str, length) == 0)
      return static_cast<int>(i);

  return -1;
}


void Audio::b64encode(const char* source, uint16_t source_length, char* dest)
{
  base64_encodestate state;
  base64_init_encodestate(&state);
  int length = base64_encode_block(source, source_length, dest, &state);
  length += base64_encode_blockend(dest + length, &state);
  dest[length] = '\0';
}


char* Audio::urlencode(const char* str, bool spaces_only)
{
  if (!str)
    return nullptr;

  const size_t length = strlen(str);
  if (length > (SIZE_MAX - 1) / 3)
    return nullptr;

  char* encoded = x_ps_malloc(length * 3 + 1);
  if (!encoded)
    return nullptr;

  char* output = encoded;
  for (const char* input = str; *input; ++input)
  {
    const unsigned char value = static_cast<unsigned char>(*input);
    if (isalnum(value) || (spaces_only && value != ' '))
      *output++ = *input;
    else
    {
      *output++ = '%';
      *output++ = HEX_DIGITS[value >> 4];
      *output++ = HEX_DIGITS[value & 0x0f];
    }
  }
  *output = '\0';
  return encoded;
}


bool Audio::latinToUTF8(char* buff, size_t bufflen, bool UTF8check)
{
  // most stations send  strings in UTF-8 but a few sends in latin. To standardize this, all latin strings are
  // converted to UTF-8. If UTF-8 is already present, nothing is done and true is returned.
  // A conversion to UTF-8 extends the string. Therefore it is necessary to know the buffer size. If the converted
  // string does not fit into the buffer, false is returned

  bool isUTF8 = true;  // assume UTF8
  size_t pos = 0;
  size_t in = 0;
  size_t out = 0;
  const size_t len = strlen(buff);
  uint8_t c;

  // We cannot detect if a given string (or byte sequence) is a UTF-8 encoded text as for example each and every series
  // of UTF-8 octets is also a valid (if nonsensical) series of Latin-1 (or some other encoding) octets.
  // However not every series of valid Latin-1 octets are valid UTF-8 series. So you can rule out strings that do not conform
  // to the UTF-8 encoding schema:

  if (UTF8check)
  {
    while (pos < len)
    {  // check first, if we have a clear UTF-8 string
      c = buff[pos];
      if (c >= 0xC2 && c <= 0xDF)
      {  // may be 2 bytes UTF8, e.g. 0xC2B5 is 'µ' (MICRO SIGN)
        if (pos + 1 == len)
        {
          isUTF8 = false;
          break;
        }
        if ((static_cast<uint8_t>(buff[pos + 1]) & 0xc0) != 0x80)
        {
          isUTF8 = false;
          break;
        }
        pos += 2;
        continue;
      }
      if (c >= 0xE0 && c <= 0xEF)
      {  // may  be 3 bytes UTF8, e.g. 0xE0A484 is 'ऄ' (DEVANAGARI LETTER SHORT A)
        if (pos + 2 >= len)
        {  //
          isUTF8 = false;
          break;
        }
        if ((static_cast<uint8_t>(buff[pos + 1]) & 0xc0) != 0x80 ||
            (static_cast<uint8_t>(buff[pos + 2]) & 0xc0) != 0x80)
        {
          isUTF8 = false;
          break;
        }
        pos += 3;
        continue;
      }
      if (c >= 0xF0 && c <= 0xF4)
      {  // may  be 4 bytes UTF8, e.g. 0xF0919AA6 (TAKRI LETTER VA)
        if (pos + 3 >= len)
        {  //
          isUTF8 = false;
          break;
        }
        if ((static_cast<uint8_t>(buff[pos + 1]) & 0xc0) != 0x80 ||
            (static_cast<uint8_t>(buff[pos + 2]) & 0xc0) != 0x80 ||
            (static_cast<uint8_t>(buff[pos + 3]) & 0xc0) != 0x80)
        {
          isUTF8 = false;
          break;
        }
        pos += 4;
        continue;
      }
      if (c >= 0x80)
      {
        isUTF8 = false;
        break;
      }
      pos++;
    }
    if (isUTF8 == true)
      return true;  // is UTF-8, do nothing
  }

  size_t required = 0;
  for (size_t i = 0; i < len; ++i)
  {
    const size_t char_size = static_cast<uint8_t>(buff[i]) < 0x80 ? 1 : 2;
    if (required >= bufflen || char_size >= bufflen - required)
      return false;

    required += char_size;
  }

  char* iso8859_1 = x_ps_strdup(buff);
  if (!iso8859_1)
  {
    log_e("oom");
    return false;
  }

  while (iso8859_1[in] != '\0')
  {
    const uint8_t value = static_cast<uint8_t>(iso8859_1[in]);
    if (value < 0x80)
    {
      buff[out] = iso8859_1[in];
      out++;
      in++;
    }
    else
    {
      buff[out] = (0xC0 | value >> 6);
      out++;
      buff[out] = (0x80 | (value & 0x3F));
      out++;
      in++;
    }
  }
  buff[out] = '\0';
  x_ps_free(&iso8859_1);
  return true;
}


void Audio::htmlToUTF8(char* str)
{  // convert HTML to UTF-8
  auto find_entity = [&](const char* p, uint32_t* codepoint, int* entity_len)
  {
    for (size_t i = 0; i < sizeof(entities) / sizeof(entities[0]); i++)
    {
      const char* name = entities[i].name;
      size_t len = strlen(name);
      if (strncmp(p + 1, name, len) == 0 && p[len + 1] == ';')
      {
        *codepoint = entities[i].codepoint;
        *entity_len = (int)(len + 2);  // &name;
        return 1;
      }
    }
    return 0;
  };

  auto codepoint_to_utf8 = [&](uint32_t cp, char* dst) {  // Convert a Codepoint (Unicode) to UTF-8, writes in DST, there is number of bytes back
    if (cp <= 0x7F)
    {
      dst[0] = cp;
      return 1;
    }
    else if (cp <= 0x7FF)
    {
      dst[0] = 0xC0 | (cp >> 6);
      dst[1] = 0x80 | (cp & 0x3F);
      return 2;
    }
    else if (cp <= 0xFFFF)
    {
      dst[0] = 0xE0 | (cp >> 12);
      dst[1] = 0x80 | ((cp >> 6) & 0x3F);
      dst[2] = 0x80 | (cp & 0x3F);
      return 3;
    }
    else if (cp <= 0x10FFFF)
    {
      dst[0] = 0xF0 | (cp >> 18);
      dst[1] = 0x80 | ((cp >> 12) & 0x3F);
      dst[2] = 0x80 | ((cp >> 6) & 0x3F);
      dst[3] = 0x80 | (cp & 0x3F);
      return 4;
    }
    return -1;  // invalid Codepoint
  };

  char* p = str;
  while (*p != '\0')
  {
    if (p[0] == '&')
    {
      uint32_t cp;
      int consumed;
      if (find_entity(p, &cp, &consumed))
      {  // looking for entity, such as &copy;
        char utf8[5] = {0};
        int len = codepoint_to_utf8(cp, utf8);
        if (len > 0)
        {
          size_t tail_len = strlen(p + consumed);
          memmove(p + len, p + consumed, tail_len + 1);
          memcpy(p, utf8, len);
          p += len;
          continue;
        }
      }
    }
    if (p[0] == '&' && p[1] == '#')
    {
      char* endptr;
      uint32_t codepoint = strtol(p + 2, &endptr, 10);

      if (*endptr == ';' && codepoint <= 0x10FFFF)
      {
        char utf8[5] = {0};
        int utf8_len = codepoint_to_utf8(codepoint, utf8);
        if (utf8_len > 0)
        {
          //    size_t entity_len = endptr - p + 1;
          size_t tail_len = strlen(endptr + 1);

          // Show residual ring to the left
          memmove(p + utf8_len, endptr + 1, tail_len + 1);  // +1 because of '\0'

          // Copy UTF-8 characters
          memcpy(p, utf8, utf8_len);

          // weiter bei neuem Zeichen
          p += utf8_len;
          continue;
        }
      }
    }
    p++;
  }
}

