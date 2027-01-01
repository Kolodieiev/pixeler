#include "WtProfile.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "manager/FileManager.h"
#include "manager/SettingsManager.h"

static constexpr char STR_APP_ROOT_DIR[] = "/lora_wt";
static constexpr char STR_PROFILES_DIR[] = "/lora_wt/profiles";
static constexpr char STR_PROFILE_EXT[] = ".wt";
static constexpr char STR_FORMAT_MAGIC[] = "PIXELER_WT_V1";
static constexpr char STR_DECODER_KEY[] = "lora_wt_dec";
static constexpr char STR_ACTIVE_PROFILE_KEY[] = "lora_wt_active";
static constexpr char HEX_CHARS[] = "0123456789ABCDEF";
static constexpr size_t MAX_PROFILE_NAME_LEN{24u};

static constexpr const char* AIR_RATE_NAMES[8]{
    "0.3k", "1.2k", "2.4k", "4.8k", "9.6k", "19.2k", "38.4k", "62.5k"};
static constexpr const char* TX_POWER_NAMES[4]{
    "Макс", "Висока", "Середня", "Низька"};
static constexpr const char* CODEC_MODE_NAMES[lora_wt::CODEC_MODE_COUNT]{
    "1200", "1300", "1400", "1600", "2400", "3200", "700C"};

static constexpr uint32_t AIR_RATE_BPS[8]{
    300u, 1200u, 2400u, 4800u, 9600u, 19200u, 38400u, 62500u};

using namespace pixeler;
using namespace lora_wt;

namespace
{
  int8_t hexCharToNibble(char c)
  {
    if (c >= '0' && c <= '9')
      return static_cast<int8_t>(c - '0');
    if (c >= 'A' && c <= 'F')
      return static_cast<int8_t>(c - 'A' + 10);
    if (c >= 'a' && c <= 'f')
      return static_cast<int8_t>(c - 'a' + 10);
    return -1;
  }

  bool parseHexKey(const String& hex, uint8_t* out_key)
  {
    if (hex.length() != WT_AES_KEY_SIZE * 2u)
      return false;

    for (size_t i{0u}; i < WT_AES_KEY_SIZE; ++i)
    {
      const int8_t hi = hexCharToNibble(hex[i * 2u]);
      const int8_t lo = hexCharToNibble(hex[i * 2u + 1u]);
      if (hi < 0 || lo < 0)
        return false;

      out_key[i] = static_cast<uint8_t>((hi << 4) | lo);
    }

    return true;
  }
}  // namespace

uint32_t WtProfile::calcConfigHash() const
{
  uint8_t buf[5u + WT_AES_KEY_SIZE]{};
  buf[0] = channel;
  buf[1] = air_data_rate;
  buf[2] = tx_power;
  buf[3] = static_cast<uint8_t>(codec_mode);
  buf[4] = encrypted ? 1u : 0u;
  if (encrypted)
    std::memcpy(buf + 5u, key, WT_AES_KEY_SIZE);

  const uint32_t hash = calcFnv1a32(buf, sizeof(buf));
  return hash == 0u ? 1u : hash;
}

bool WtProfileStore::ensureDir()
{
  if (!_fs.isMounted())
    return false;

  if (!_fs.dirExistSilently(STR_APP_ROOT_DIR) && !_fs.createDir(STR_APP_ROOT_DIR))
    return false;

  if (!_fs.dirExistSilently(STR_PROFILES_DIR) && !_fs.createDir(STR_PROFILES_DIR))
    return false;

  return true;
}

std::vector<String> WtProfileStore::listProfiles()
{
  std::vector<String> names;
  if (!ensureDir())
    return names;

  std::vector<FileInfo> entries;
  const std::vector<String> exts{String(STR_PROFILE_EXT)};
  if (!_fs.indexFilesByExt(STR_PROFILES_DIR, exts, entries))
    return names;

  const size_t ext_len = std::strlen(STR_PROFILE_EXT);
  names.reserve(entries.size());

  for (const FileInfo& entry : entries)
  {
    String fname = entry.getName();
    if (fname.length() > ext_len && fname.endsWith(STR_PROFILE_EXT))
      fname.remove(fname.length() - ext_len);

    if (isValidName(fname))
      names.push_back(fname);
  }

  std::sort(names.begin(), names.end(), [](const String& a, const String& b)
            { return a.compareTo(b) < 0; });

  return names;
}

bool WtProfileStore::load(const String& name, WtProfile& out_profile)
{
  if (!_fs.isMounted() || !isValidName(name))
    return false;

  const String path = buildPath(name);
  if (!_fs.fileExistSilently(path.c_str()))
    return false;

  const String text = _fs.readFileToStr(path);
  if (text.isEmpty() || !deserialize(text, out_profile))
    return false;

  out_profile.name = name;
  return true;
}

bool WtProfileStore::save(const WtProfile& profile)
{
  if (!ensureDir() || !isValidName(profile.name))
    return false;

  const String content = serialize(profile);
  if (content.isEmpty())
    return false;

  const String path = buildPath(profile.name);
  return _fs.writeFileExact(path.c_str(), content.c_str(), content.length());
}

bool WtProfileStore::remove(const String& name)
{
  if (!_fs.isMounted() || !isValidName(name))
    return false;

  const String path = buildPath(name);
  if (!_fs.fileExistSilently(path.c_str()))
    return false;

  return _fs.wipeFile(path.c_str());
}

String WtProfileStore::buildPath(const String& name)
{
  String path;
  path.reserve(std::strlen(STR_PROFILES_DIR) + 1u + name.length() + std::strlen(STR_PROFILE_EXT));
  path += STR_PROFILES_DIR;
  path += '/';
  path += name;
  path += STR_PROFILE_EXT;
  return path;
}

bool WtProfileStore::isValidName(const String& name)
{
  if (name.isEmpty() || name.length() > MAX_PROFILE_NAME_LEN)
    return false;

  if (name.equals(".") || name.equals(".."))
    return false;

  for (size_t i{0u}; i < name.length(); ++i)
  {
    const char c = name[i];
    if (static_cast<uint8_t>(c) < 0x20u || c == '/' || c == '\\' ||
        c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
      return false;
  }

  return true;
}

String WtProfileStore::serialize(const WtProfile& profile)
{
  String out;
  out.reserve(192u);
  out += STR_FORMAT_MAGIC;
  out += "\nch=";
  out += String(profile.channel);
  out += "\nrate=";
  out += String(profile.air_data_rate);
  out += "\npwr=";
  out += String(profile.tx_power);
  out += "\ncodec=";
  out += String(static_cast<uint8_t>(profile.codec_mode));
  out += "\nenc=";
  out += profile.encrypted ? '1' : '0';
  out += "\nkey=";

  for (size_t i{0u}; i < WT_AES_KEY_SIZE; ++i)
  {
    out += HEX_CHARS[(profile.key[i] >> 4) & 0x0Fu];
    out += HEX_CHARS[profile.key[i] & 0x0Fu];
  }

  out += '\n';
  return out;
}

bool WtProfileStore::deserialize(const String& text, WtProfile& out_profile)
{
  WtProfile parsed{};
  bool has_magic{false};
  bool has_ch{false};
  bool has_rate{false};
  bool has_pwr{false};
  bool has_codec{false};
  bool has_enc{false};
  bool has_key{false};

  size_t pos{0u};
  const size_t len = text.length();

  while (pos < len)
  {
    int nl = text.indexOf('\n', static_cast<unsigned int>(pos));
    const size_t line_end = (nl < 0) ? len : static_cast<size_t>(nl);
    String line = text.substring(static_cast<unsigned int>(pos), static_cast<unsigned int>(line_end));
    line.trim();
    pos = line_end + 1u;

    if (line.isEmpty())
      continue;

    if (!has_magic)
    {
      if (!line.equals(STR_FORMAT_MAGIC))
        return false;

      has_magic = true;
      continue;
    }

    const int eq = line.indexOf('=');
    if (eq <= 0)
      continue;

    const String key = line.substring(0u, static_cast<unsigned int>(eq));
    const String val = line.substring(static_cast<unsigned int>(eq + 1));

    if (key.equals("ch"))
    {
      const long v = val.toInt();
      if (v < 0 || v > 83)
        return false;
      parsed.channel = static_cast<uint8_t>(v);
      has_ch = true;
    }
    else if (key.equals("rate"))
    {
      const long v = val.toInt();
      if (v < 0 || v > 7)
        return false;
      parsed.air_data_rate = static_cast<uint8_t>(v);
      has_rate = true;
    }
    else if (key.equals("pwr"))
    {
      const long v = val.toInt();
      if (v < 0 || v > 3)
        return false;
      parsed.tx_power = static_cast<uint8_t>(v);
      has_pwr = true;
    }
    else if (key.equals("codec"))
    {
      const long v = val.toInt();
      if (v < 0 || v >= static_cast<long>(CODEC_MODE_COUNT))
        return false;
      parsed.codec_mode = static_cast<CodecMode>(v);
      has_codec = true;
    }
    else if (key.equals("enc"))
    {
      parsed.encrypted = (val.toInt() != 0);
      has_enc = true;
    }
    else if (key.equals("key"))
    {
      if (!parseHexKey(val, parsed.key))
        return false;
      has_key = true;
    }
  }

  if (!has_magic || !has_ch || !has_rate || !has_pwr || !has_codec || !has_enc || !has_key)
    return false;

  out_profile = parsed;
  return true;
}

void WtProfileStore::loadDecoderSettings(WtDecoderSettings& out_settings)
{
  const String saved = SettingsManager::get(STR_DECODER_KEY);
  unsigned pf, bass, lpf;
  int beta_pct, gamma_pct, vol;
  char tail;

  if (sscanf(saved.c_str(), "%1u,%1u,%3d,%3d,%3d,%1u%c",
             &pf, &bass, &beta_pct, &gamma_pct, &vol, &lpf, &tail) != 6)
    return;

  if (beta_pct < 0 || beta_pct > 100 || gamma_pct < 0 || gamma_pct > 100 || vol < -12 || vol > 12)
    return;

  out_settings.lpc_post_filter = (pf != 0u);
  out_settings.bass_boost = (bass != 0u);
  out_settings.lpc_beta = static_cast<float>(beta_pct) * 0.01f;
  out_settings.lpc_gamma = static_cast<float>(gamma_pct) * 0.01f;
  out_settings.volume_db = static_cast<int16_t>(vol);
  out_settings.output_lpf = (lpf != 0u);
}

bool WtProfileStore::saveDecoderSettings(const WtDecoderSettings& settings)
{
  if (!_fs.isMounted())
    return false;

  const int beta_pct = static_cast<int>(settings.lpc_beta * 100.0f + 0.5f);
  const int gamma_pct = static_cast<int>(settings.lpc_gamma * 100.0f + 0.5f);

  char buf[40];
  snprintf(buf, sizeof(buf), "%u,%u,%d,%d,%d,%u",
           settings.lpc_post_filter ? 1u : 0u,
           settings.bass_boost ? 1u : 0u,
           beta_pct,
           gamma_pct,
           static_cast<int>(settings.volume_db),
           settings.output_lpf ? 1u : 0u);

  return SettingsManager::set(STR_DECODER_KEY, String(buf));
}

String WtProfileStore::loadActiveProfileName()
{
  return SettingsManager::get(STR_ACTIVE_PROFILE_KEY);
}

void WtProfileStore::saveActiveProfileName(const String& name)
{
  if (_fs.isMounted())
    SettingsManager::set(STR_ACTIVE_PROFILE_KEY, name);
}

const char* WtProfileStore::airRateToStr(uint8_t air_rate)
{
  return (air_rate < 8u) ? AIR_RATE_NAMES[air_rate] : "?";
}

const char* WtProfileStore::txPowerToStr(uint8_t tx_power)
{
  return (tx_power < 4u) ? TX_POWER_NAMES[tx_power] : "?";
}

const char* WtProfileStore::codecModeToStr(CodecMode mode)
{
  const uint8_t idx = static_cast<uint8_t>(mode);
  return (idx < CODEC_MODE_COUNT) ? CODEC_MODE_NAMES[idx] : "?";
}

bool WtProfileStore::isAirRateSufficient(uint8_t air_rate, CodecMode mode, bool encrypted)
{
  if (air_rate >= 8u)
    return false;

  const uint8_t frames = getFramesPerPacket(mode);
  const uint8_t frame_bytes = getCodecFrameBytes(mode);
  const uint32_t frame_ms = (mode == CODEC_2400 || mode == CODEC_3200) ? 20u : 40u;
  const uint32_t pkt_ms = static_cast<uint32_t>(frames) * frame_ms;
  const uint32_t pkt_bytes = sizeof(RadioPacketHeader) + (encrypted ? WT_AES_OVERHEAD : 0u) +
      static_cast<uint32_t>(frames) * frame_bytes;

  // Враховуємо ~60% оверхеду (преамбула/PHY-заголовок LoRa, UART-фреймінг, кодування та AES)
  const uint32_t required_bps = (pkt_bytes * 8000u * 16u) / (pkt_ms * 10u);
  return AIR_RATE_BPS[air_rate] >= required_bps;
}
