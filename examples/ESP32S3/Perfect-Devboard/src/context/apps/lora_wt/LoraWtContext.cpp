#include "LoraWtContext.h"

#include <cstdio>
#include <cstring>

#include "../../WidgetCreator.h"
#include "context/apps/AppsContext.h"
#include "lib/aes256/aes256.h"
#include "widget/menu/item/SpinItem.h"

static constexpr uint8_t MAX_GPIO_PIN{SOC_GPIO_PIN_COUNT - 1u};
static constexpr uint16_t HEADER_H{DISPLAY_CUTOUT > 24 ? DISPLAY_CUTOUT : 26};
static constexpr uint16_t FOOTER_H{DISPLAY_CUTOUT > 20 ? DISPLAY_CUTOUT : 26};
static constexpr uint16_t SAFE_X{DISPLAY_CUTOUT > 0 ? DISPLAY_CUTOUT : DISPLAY_PADDING};
static constexpr uint8_t LIST_ITEMS_NUM{UI_HEIGHT >= 300 ? 6u : 4u};
static constexpr uint8_t EDIT_ITEMS_NUM{UI_HEIGHT >= 300 ? 6u : 4u};
static constexpr size_t MAX_TEXT_INPUT_LEN{24u};
static constexpr uint32_t WORKER_TASK_STACK{12288u};
static constexpr UBaseType_t WORKER_TASK_PRIO{12u};
static constexpr BaseType_t WORKER_TASK_CORE{1};
static constexpr uint32_t WORKER_POLL_TIMEOUT_MS{50u};

static constexpr char STR_APP_TITLE[] = "Цифрова рація";
static constexpr char STR_PROFILES_TITLE[] = "Профілі зв'язку";
static constexpr char STR_DECODER_TITLE[] = "Декодер звуку";
static constexpr char STR_I2C_TITLE[] = "Налаштування I2C";
static constexpr char STR_HELP_TITLE[] = "Інструкція";
static constexpr char STR_SHARE_TITLE[] = "Поділитися профілем";
static constexpr char STR_RECEIVE_TITLE[] = "Отримання профілю";

static constexpr char STR_HINT_MAIN[] = "R_DN: меню  R_UP: пінг  BACK: вихід";
static constexpr char STR_HINT_LIST[] = "OK: вибір   BACK: назад";
static constexpr char STR_HINT_EDIT[] = "OK: ред./дія   BACK: назад";
static constexpr char STR_HINT_SAVE_BACK[] = "OK: ред.   BACK: застосувати";
static constexpr char STR_HINT_SHARE[] = "BACK: зупинити";
static constexpr char STR_HINT_HELP[] = "< >: стор.   BACK: назад";

static constexpr uint8_t HELP_PAGE_COUNT{5u};
static constexpr const char* HELP_TITLES[HELP_PAGE_COUNT]{
    "1/5. Підключення модуля",
    "2/5. Профілі зв'язку",
    "3/5. Обмін профілями",
    "4/5. Передача та прийом",
    "5/5. Декодер звуку"};
static constexpr const char* HELP_BODIES[HELP_PAGE_COUNT]{
    "З'єднайте модуль з платою по шині I2C (SDA, SCL) та підключіть пін INT.\n\n"
    "У меню \"Налаштування I2C\" задайте порт і піни. Статус з'єднання оновлюється автоматично.",

    "У \"Профілі зв'язку\" створіть профіль: канал, швидкість, потужність, кодек (700C-3200) та шифрування AES-256.\n\n"
    "Позначка (!) біля швидкості означає замалу пропускну здатність для обраного кодека.\n"
    "\"Дублювати\" копіює параметри й ключ у новий профіль.",

    "Для передачі ключа оберіть профіль -> \"Поділитися\". Плата створить AP PixelerWT на мін. потужності та покаже пароль.\n\n"
    "На іншій платі оберіть \"+ Отримати по WiFi\", введіть пароль і задайте ім'я профілю.",

    "Застосуйте профіль: налаштування автоматично передадуться на модуль (та відновляться після перепідключення).\n\n"
    "Утримуйте кнопку PTT на модулі для передачі (TX). Вхідний голос (RX) декодується автоматично.",

    "Меню \"Декодер звуку\" змінює лише прийом на цій платі в реальному часі.\n\n"
    "Налаштуйте LPC-фільтр, підсилення басів, Beta/Gamma, гучність і фільтр ВЧ під власний слух."};

using namespace pixeler;
using namespace lora_wt;

namespace
{
  void stepGpioPin(uint8_t& pin, bool forward, uint8_t skip1, uint8_t skip2)
  {
    int32_t next = pin;
    for (int32_t i{0}; i <= MAX_GPIO_PIN; ++i)
    {
      next = forward ? (next >= MAX_GPIO_PIN ? 0 : next + 1) : (next <= 0 ? MAX_GPIO_PIN : next - 1);
      if (next != skip1 && next != skip2 && digitalPinIsValid(next))
      {
        pin = static_cast<uint8_t>(next);
        return;
      }
    }
  }

  SpinItem* createSpinItem(uint16_t id, const char* label, float min_v, float max_v, float val)
  {
    SpinItem* item = new SpinItem(id);
    item->setBackColor(COLOR_MENU_ITEM);
    item->setFocusBorderColor(THEME_FOCUS_BORDER);
    item->setFocusBackColor(COLOR_FOCUS_BACK);
    item->setChangingBorder(true);
    item->setChangingBack(true);
    item->setLabel(WidgetCreator::getItemLabel(label, font_10x20));
    item->getSpin()->setFont(font_10x20);
    item->getSpin()->setWidth(54);
    item->getSpin()->setBackColor(COLOR_MENU_ITEM);
    item->getSpin()->setTextColor(THEME_TEXT);
    item->getSpin()->setStep(1.0f);
    item->setMin(min_v);
    item->setMax(max_v);
    item->setValue(val);
    return item;
  }

  String formatFreqMhz(uint8_t channel, LoraHardwareType lora_type)
  {
    const uint32_t khz = channelToFreqKhz(channel, lora_type);
    char buf[24];
    snprintf(buf, sizeof(buf), "%lu.%03lu МГц",
             static_cast<unsigned long>(khz / 1000u),
             static_cast<unsigned long>(khz % 1000u));
    return String(buf);
  }
}  // namespace

LoraWtContext::LoraWtContext()
{
  setCpuFrequency(FREQ_MAX);

  _worker_mutex = xSemaphoreCreateMutex();

  WtModuleLink::loadI2cConfig(_i2c_cfg);
  WtProfileStore::loadDecoderSettings(_decoder_settings);

  const String last_active = WtProfileStore::loadActiveProfileName();
  if (!last_active.isEmpty() && WtProfileStore::load(last_active, _active_profile))
    _has_active_profile = true;

  initHardware();
  showMainScreen();
}

LoraWtContext::~LoraWtContext()
{
  _transfer.stop();
  stopWorker();
  _link.end();
  _audio.end();

  if (_worker_mutex)
  {
    vSemaphoreDelete(_worker_mutex);
    _worker_mutex = nullptr;
  }
}

bool LoraWtContext::loop()
{
  if (_status_dirty.exchange(false, std::memory_order_acq_rel) && _in_main_screen)
    updateMainStatusUI();

  return true;
}

void LoraWtContext::update()
{
  if (_state_handler)
    (this->*_state_handler)();
}

void LoraWtContext::initHardware()
{
  stopWorker();

  _audio.begin(_decoder_settings);

  _link.setAudioHandler([this](CodecMode mode, const uint8_t* data, uint8_t len)
                        { _audio.decodeAndPlay(mode, data, len); });

  const bool bus_ok = _link.begin(_i2c_cfg);

  if (_has_active_profile)
    _link.setActiveProfile(_active_profile);

  if (_worker_mutex && xSemaphoreTake(_worker_mutex, portMAX_DELAY) == pdTRUE)
  {
    _cached_bus_ready = bus_ok;
    _cached_status = _link.getStatus();
    xSemaphoreGive(_worker_mutex);
  }

  if (bus_ok)
    startWorker();
}

void LoraWtContext::startWorker()
{
  if (_worker_running.load())
    return;

  _worker_stop.store(false);
  _worker_running.store(true);

  TaskHandle_t handle{nullptr};
  const BaseType_t res = xTaskCreatePinnedToCore(
      workerTask, "wtWorker", WORKER_TASK_STACK, this, WORKER_TASK_PRIO, &handle, WORKER_TASK_CORE);

  if (res != pdPASS || !handle)
  {
    _worker_running.store(false);
    log_e("Не вдалося створити задачу wtWorker");
    return;
  }

  _worker_task.store(handle, std::memory_order_release);
  attachIntIsr();
  xTaskNotifyGive(handle);
}

void LoraWtContext::stopWorker()
{
  detachIntIsr();

  if (!_worker_running.load())
    return;

  _worker_stop.store(true);
  TaskHandle_t handle = _worker_task.load(std::memory_order_acquire);
  if (handle)
    xTaskNotifyGive(handle);

  while (_worker_running.load())
    delay(5);

  _worker_task.store(nullptr, std::memory_order_release);
}

void LoraWtContext::attachIntIsr()
{
  if (_attached_int_pin >= 0 || !digitalPinIsValid(_i2c_cfg.int_pin))
    return;

  attachInterruptArg(_i2c_cfg.int_pin, onIntIsr, this, RISING);
  _attached_int_pin = static_cast<int8_t>(_i2c_cfg.int_pin);
}

void LoraWtContext::detachIntIsr()
{
  if (_attached_int_pin < 0)
    return;

  detachInterrupt(static_cast<uint8_t>(_attached_int_pin));
  _attached_int_pin = -1;
}

void IRAM_ATTR LoraWtContext::onIntIsr(void* arg)
{
  LoraWtContext* self = static_cast<LoraWtContext*>(arg);
  TaskHandle_t handle = self->_worker_task.load(std::memory_order_relaxed);
  if (!handle)
    return;

  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(handle, &woken);
  if (woken == pdTRUE)
    portYIELD_FROM_ISR();
}

void LoraWtContext::workerTask(void* arg)
{
  LoraWtContext* self = static_cast<LoraWtContext*>(arg);
  self->runWorker();
  self->_worker_running.store(false);
  vTaskDelete(nullptr);
}

void LoraWtContext::runWorker()
{
  while (!_worker_stop.load())
  {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(WORKER_POLL_TIMEOUT_MS));
    if (_worker_stop.load())
      break;

    // Застосовуємо відкладені зміни профілю або декодера від GUI
    ProfileAction prof_act{PROF_ACT_NONE};
    WtProfile next_prof{};
    bool dec_dirty{false};
    WtDecoderSettings next_dec{};

    if (_worker_mutex && xSemaphoreTake(_worker_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
    {
      if (_pending_profile_action != PROF_ACT_NONE)
      {
        prof_act = _pending_profile_action;
        if (prof_act == PROF_ACT_SET)
          next_prof = _pending_profile;
        _pending_profile_action = PROF_ACT_NONE;
      }

      if (_pending_decoder_dirty)
      {
        dec_dirty = true;
        next_dec = _pending_decoder_settings;
        _pending_decoder_dirty = false;
      }

      xSemaphoreGive(_worker_mutex);
    }

    if (prof_act == PROF_ACT_SET)
      _link.setActiveProfile(next_prof);
    else if (prof_act == PROF_ACT_CLEAR)
      _link.clearActiveProfile();

    if (dec_dirty)
      _audio.applySettings(next_dec);

    if (_force_sync_requested.exchange(false, std::memory_order_acq_rel))
      _link.forceSync();

    bool read_any{false};
    const bool status_changed = _link.poll(&read_any);
    _audio.tick();

    if (status_changed && _worker_mutex && xSemaphoreTake(_worker_mutex, pdMS_TO_TICKS(10)) == pdTRUE)
    {
      _cached_bus_ready = _link.isBusReady();
      _cached_status = _link.getStatus();
      xSemaphoreGive(_worker_mutex);
      _status_dirty.store(true, std::memory_order_release);
    }

    // Якщо прочитали фрейм і на лінії INT усе ще є дані, продовжуємо без 50-мс паузи
    if (read_any && !_worker_stop.load() && digitalPinIsValid(_i2c_cfg.int_pin) &&
        digitalRead(_i2c_cfg.int_pin) == HIGH)
    {
      TaskHandle_t handle = _worker_task.load(std::memory_order_relaxed);
      if (handle)
        xTaskNotifyGive(handle);
      delay(1);
    }
  }
}

WtModuleStatus LoraWtContext::getCachedStatus(bool* out_bus_ready) const
{
  WtModuleStatus copy{};
  bool bus_ok{false};
  if (_worker_mutex && xSemaphoreTake(_worker_mutex, pdMS_TO_TICKS(20)) == pdTRUE)
  {
    copy = _cached_status;
    bus_ok = _cached_bus_ready;
    xSemaphoreGive(_worker_mutex);
  }
  if (out_bus_ready)
    *out_bus_ready = bus_ok;
  return copy;
}

void LoraWtContext::applyActiveProfile(const WtProfile& profile)
{
  _active_profile = profile;
  _has_active_profile = true;
  WtProfileStore::saveActiveProfileName(profile.name);

  if (_worker_mutex && xSemaphoreTake(_worker_mutex, portMAX_DELAY) == pdTRUE)
  {
    _pending_profile = profile;
    _pending_profile_action = PROF_ACT_SET;
    xSemaphoreGive(_worker_mutex);
  }

  TaskHandle_t handle = _worker_task.load(std::memory_order_acquire);
  if (handle)
    xTaskNotifyGive(handle);
}

void LoraWtContext::requestClearActiveProfile()
{
  if (_worker_mutex && xSemaphoreTake(_worker_mutex, portMAX_DELAY) == pdTRUE)
  {
    _pending_profile_action = PROF_ACT_CLEAR;
    xSemaphoreGive(_worker_mutex);
  }

  TaskHandle_t handle = _worker_task.load(std::memory_order_acquire);
  if (handle)
    xTaskNotifyGive(handle);
}

void LoraWtContext::requestForceSync()
{
  _force_sync_requested.store(true, std::memory_order_release);
  TaskHandle_t handle = _worker_task.load(std::memory_order_acquire);
  if (handle)
    xTaskNotifyGive(handle);
}

void LoraWtContext::pushDecoderSettingsToWorker()
{
  if (_worker_mutex && xSemaphoreTake(_worker_mutex, portMAX_DELAY) == pdTRUE)
  {
    _pending_decoder_settings = _decoder_settings;
    _pending_decoder_dirty = true;
    xSemaphoreGive(_worker_mutex);
  }

  TaskHandle_t handle = _worker_task.load(std::memory_order_acquire);
  if (handle)
    xTaskNotifyGive(handle);
}

void LoraWtContext::addFooterHint(const char* text)
{
  Label* hint = new Label(ID_HINT_LBL);
  hint->setText(text);
  hint->setFont(font_unifont);
  hint->setAlign(IWidget::ALIGN_CENTER);
  hint->setGravity(IWidget::GRAVITY_CENTER);
  hint->setBackColor(COLOR_MAIN_BACK);
  hint->setTextColor(THEME_EDITOR_HINT);
  hint->setWidth(UI_WIDTH - SAFE_X * 2);
  hint->setHeight(FOOTER_H);
  hint->setPos(SAFE_X, UI_HEIGHT - FOOTER_H);
  getLayout()->addWidget(hint);
}

void LoraWtContext::clearScreenPtrs()
{
  _conn_dot_lbl = nullptr;
  _status_lbl = nullptr;
  _signal_lbl = nullptr;
  _profile_lbl = nullptr;
  _freq_lbl = nullptr;
  _params_lbl = nullptr;
  _crypto_lbl = nullptr;
  _card_status_lbl = nullptr;
  _card_sub_lbl = nullptr;
  _menu = nullptr;
  _ctx_menu = nullptr;
  _scrollbar = nullptr;
  _textbox = nullptr;
  _keyboard = nullptr;
}

// -----------------------------------------------------------------------------
// Головний екран
// -----------------------------------------------------------------------------

void LoraWtContext::showMainScreen()
{
  _transfer.stop();
  clearScreenPtrs();
  _state_handler = &LoraWtContext::handleMainState;
  _in_main_screen = true;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_APP_TITLE);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  // Круглий індикатор стану підключення модуля у правому верхньому куті
  constexpr uint16_t DOT_SIZE{14u};
  _conn_dot_lbl = new Label(ID_CONN_DOT_LBL);
  _conn_dot_lbl->setText("");
  _conn_dot_lbl->setWidth(DOT_SIZE);
  _conn_dot_lbl->setHeight(DOT_SIZE);
  _conn_dot_lbl->setCornerRadius(DOT_SIZE / 2u);
  _conn_dot_lbl->setBorder(true);
  _conn_dot_lbl->setBorderColor(THEME_TEXT);
  _conn_dot_lbl->setBackColor(THEME_ERROR);
  _conn_dot_lbl->setPos(UI_WIDTH - SAFE_X - DOT_SIZE - 2u, (HEADER_H - DOT_SIZE) / 2u);
  layout->addWidget(_conn_dot_lbl);

  const uint16_t content_w = UI_WIDTH - SAFE_X * 2;
  const uint16_t content_h = UI_HEIGHT - HEADER_H - FOOTER_H - DISPLAY_PADDING * 2;
  const uint16_t row_h = content_h / 6u;
  uint16_t y = HEADER_H + DISPLAY_PADDING;

  auto makeRow = [&](WidgetID id, const uint8_t* font, uint16_t back, uint16_t color, bool border) -> Label*
  {
    Label* lbl = new Label(id);
    lbl->setFont(font);
    lbl->setAlign(IWidget::ALIGN_CENTER);
    lbl->setGravity(IWidget::GRAVITY_CENTER);
    lbl->setBackColor(back);
    lbl->setTextColor(color);
    lbl->setBorder(border);
    if (border)
      lbl->setBorderColor(THEME_FOCUS_BORDER);
    lbl->setCornerRadius(4);
    lbl->setWidth(content_w);
    lbl->setHeight(row_h > 4 ? row_h - 3 : row_h);
    lbl->setPos(SAFE_X, y);
    y += row_h;
    layout->addWidget(lbl);
    return lbl;
  };

  _status_lbl = makeRow(ID_STATUS_LBL, font_10x20, THEME_NOTICE_BACK, THEME_TEXT, true);
  _signal_lbl = makeRow(ID_SIGNAL_LBL, font_unifont, COLOR_MAIN_BACK, THEME_TEXT, false);
  _profile_lbl = makeRow(ID_PROFILE_LBL, font_10x20, COLOR_MAIN_BACK, THEME_TEXT_ACCENT, false);
  _freq_lbl = makeRow(ID_FREQ_LBL, font_unifont, COLOR_MAIN_BACK, THEME_TEXT, false);
  _params_lbl = makeRow(ID_PARAMS_LBL, font_unifont, COLOR_MAIN_BACK, THEME_TEXT, false);
  _crypto_lbl = makeRow(ID_CRYPTO_LBL, font_unifont, COLOR_MAIN_BACK, THEME_TEXT, false);

  addFooterHint(STR_HINT_MAIN);
  updateMainStatusUI();
}

void LoraWtContext::updateMainStatusUI()
{
  if (!_status_lbl)
    return;

  bool bus_ready{false};
  const WtModuleStatus st = getCachedStatus(&bus_ready);
  const bool rate_ok = !_has_active_profile || WtProfileStore::isAirRateSufficient(
      _active_profile.air_data_rate, _active_profile.codec_mode, _active_profile.encrypted);
  uint16_t dot_color{THEME_ERROR};

  if (!bus_ready)
  {
    _status_lbl->setText("Помилка шини I2C");
    _status_lbl->setTextColor(THEME_ERROR);
    _status_lbl->setBorderColor(THEME_ERROR);
    _signal_lbl->setText("Перевірте налаштування I2C");
  }
  else if (!st.connected)
  {
    _status_lbl->setText("Модуль не підключено");
    _status_lbl->setTextColor(THEME_ERROR);
    _status_lbl->setBorderColor(THEME_ERROR);
    _signal_lbl->setText("Очікування відповіді I2C...");
  }
  else if (!st.lora_hw_ok)
  {
    _status_lbl->setText("Помилка модуля LoRa");
    _status_lbl->setTextColor(THEME_ERROR);
    _status_lbl->setBorderColor(THEME_ERROR);
    _signal_lbl->setText(WtModuleLink::loraTypeToStr(st.lora_type));
  }
  else if (st.tx_active)
  {
    dot_color = THEME_TEXT_ACCENT;
    _status_lbl->setText("ПЕРЕДАЧА (TX)");
    _status_lbl->setTextColor(THEME_TEXT_ACCENT);
    _status_lbl->setBorderColor(THEME_TEXT_ACCENT);
  }
  else if (st.rx_active)
  {
    dot_color = THEME_SUCCESS;
    _status_lbl->setText("ПРИЙОМ (RX)");
    _status_lbl->setTextColor(THEME_SUCCESS);
    _status_lbl->setBorderColor(THEME_SUCCESS);
  }
  else if (!_has_active_profile)
  {
    dot_color = THEME_TEXT_ACCENT;
    _status_lbl->setText("Профіль не обрано");
    _status_lbl->setTextColor(THEME_TEXT_ACCENT);
    _status_lbl->setBorderColor(THEME_CONTEXT_BORDER);
  }
  else if (!st.remote_configured)
  {
    dot_color = (st.last_cfg_result == CFG_OK) ? THEME_TEXT_ACCENT : THEME_ERROR;
    if (st.last_cfg_result == CFG_ERR_LORA_APPLY)
      _status_lbl->setText("Помилка конфігу LoRa");
    else if (st.last_cfg_result == CFG_ERR_CODEC)
      _status_lbl->setText("Помилка Codec2");
    else if (st.last_cfg_result == CFG_ERR_INVALID_PARAM)
      _status_lbl->setText("Невірні параметри");
    else
      _status_lbl->setText("Синхронізація...");
    _status_lbl->setTextColor(dot_color);
    _status_lbl->setBorderColor(dot_color);
  }
  else if (!rate_ok)
  {
    dot_color = THEME_TEXT_ACCENT;
    _status_lbl->setText("Замала швидк. LoRa!");
    _status_lbl->setTextColor(THEME_TEXT_ACCENT);
    _status_lbl->setBorderColor(THEME_TEXT_ACCENT);
  }
  else
  {
    dot_color = THEME_SUCCESS;
    String s = "Готовий (";
    s += WtModuleLink::loraTypeToStr(st.lora_type);
    s += ')';
    _status_lbl->setText(s);
    _status_lbl->setTextColor(THEME_SUCCESS);
    _status_lbl->setBorderColor(THEME_SUCCESS);
  }

  if (_conn_dot_lbl)
    _conn_dot_lbl->setBackColor(dot_color);

  if (st.connected && st.lora_hw_ok)
  {
    char sig_buf[48];
    if (st.last_rssi != 0 || st.last_snr != 0)
      snprintf(sig_buf, sizeof(sig_buf), "RSSI: %d дБм   SNR: %d дБ",
               static_cast<int>(st.last_rssi), static_cast<int>(st.last_snr));
    else
      snprintf(sig_buf, sizeof(sig_buf), "LoRa: %s  Мікр: %s",
               WtModuleLink::loraTypeToStr(st.lora_type),
               st.mic_ok ? "OK" : "Помилка");
    _signal_lbl->setText(sig_buf);
  }

  if (_has_active_profile)
  {
    String prof_str = "Профіль: ";
    prof_str += _active_profile.name;
    _profile_lbl->setText(prof_str);

    char freq_buf[48];
    const String freq_mhz = formatFreqMhz(_active_profile.channel, st.lora_type);
    snprintf(freq_buf, sizeof(freq_buf), "CH %u  (%s)", _active_profile.channel, freq_mhz.c_str());
    _freq_lbl->setText(freq_buf);

    char params_buf[48];
    snprintf(params_buf, sizeof(params_buf), "Швидк: %s%s  Кодек: %s",
             WtProfileStore::airRateToStr(_active_profile.air_data_rate),
             rate_ok ? "" : "(!)",
             WtProfileStore::codecModeToStr(_active_profile.codec_mode));
    _params_lbl->setText(params_buf);
    _params_lbl->setTextColor(rate_ok ? THEME_TEXT : THEME_ERROR);

    char crypto_buf[64];
    if (_active_profile.encrypted)
    {
      const uint16_t short_id = static_cast<uint16_t>(calcKeyId(_active_profile.key) & 0xFFFFu);
      snprintf(crypto_buf, sizeof(crypto_buf), "AES-256 [%04X]  %s",
               static_cast<unsigned>(short_id),
               WtProfileStore::txPowerToStr(_active_profile.tx_power));
    }
    else
    {
      snprintf(crypto_buf, sizeof(crypto_buf), "Відкритий  Потужн: %s",
               WtProfileStore::txPowerToStr(_active_profile.tx_power));
    }
    _crypto_lbl->setText(crypto_buf);
  }
  else
  {
    _profile_lbl->setText("Профіль: Не обрано");
    _freq_lbl->setText("Частота: ---");
    _params_lbl->setText("Швидк: ---   Кодек: ---");
    _params_lbl->setTextColor(THEME_TEXT);
    _crypto_lbl->setText("Оберіть або створіть профіль");
  }
}

void LoraWtContext::handleMainState()
{
  if (_input.isReleased(BTN_BACK))
  {
    openContext(new AppsContext());
    return;
  }

  if (_input.isReleased(BTN_R_UP))
  {
    requestForceSync();
    showToast("Опитування модуля...");
    return;
  }

  if (_input.isReleased(BTN_R_DOWN))
    showMainMenu();
}

void LoraWtContext::showMainMenu()
{
  _state_handler = &LoraWtContext::handleMainMenuState;

  _ctx_menu = WidgetCreator::getContextMenu(ID_CTX_MENU);
  const uint16_t menu_w = UI_WIDTH - SAFE_X * 4;
  const uint16_t menu_h = 140u;
  _ctx_menu->setWidth(menu_w);
  _ctx_menu->setHeight(menu_h);
  _ctx_menu->setItemHeight((menu_h - 6u) / 4u);
  _ctx_menu->setPos((UI_WIDTH - menu_w) / 2u, (UI_HEIGHT - menu_h) / 2u);

  auto addCtx = [this](uint16_t id, const char* title)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    item->setLabel(WidgetCreator::getItemLabel(title, font_10x20));
    _ctx_menu->addItem(item);
  };

  addCtx(ID_MAIN_PROFILES, "Профілі зв'язку");
  addCtx(ID_MAIN_DECODER, "Декодер звуку");
  addCtx(ID_MAIN_I2C, "Налаштування I2C");
  addCtx(ID_MAIN_HELP, "Інструкція");

  getLayout()->addWidget(_ctx_menu);
}

void LoraWtContext::hideContextMenu()
{
  if (_ctx_menu)
  {
    getLayout()->delWidgetByID(ID_CTX_MENU);
    _ctx_menu = nullptr;
  }
}

void LoraWtContext::handleMainMenuState()
{
  if (_input.isReleased(BTN_BACK))
  {
    hideContextMenu();
    _state_handler = &LoraWtContext::handleMainState;
    return;
  }

  if (_input.isHolded(BTN_UP))
  {
    _ctx_menu->focusUp();
  }
  else if (_input.isHolded(BTN_DOWN))
  {
    _ctx_menu->focusDown();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t id = _ctx_menu->getCurrItemID();
    hideContextMenu();

    if (id == ID_MAIN_PROFILES)
      showProfilesScreen();
    else if (id == ID_MAIN_DECODER)
      showDecoderSettingsScreen();
    else if (id == ID_MAIN_I2C)
      showI2cSettingsScreen();
    else if (id == ID_MAIN_HELP)
      showHelpScreen();
  }
}

// -----------------------------------------------------------------------------
// Список профілів та контекстне меню профілю
// -----------------------------------------------------------------------------

void LoraWtContext::showProfilesScreen()
{
  clearScreenPtrs();
  _state_handler = &LoraWtContext::handleProfilesState;
  _in_main_screen = false;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_PROFILES_TITLE);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H - DISPLAY_PADDING);
  _menu->setItemHeight(_menu->getHeight() / LIST_ITEMS_NUM - 2);
  _menu->setPos(DISPLAY_PADDING, HEADER_H + DISPLAY_PADDING);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_menu->getHeight());
  _scrollbar->setPos(_menu->getWidth() + _menu->getXPos(), _menu->getYPos());
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  MenuItem* new_item = WidgetCreator::getMenuItem(ID_PROF_NEW);
  new_item->setLabel(WidgetCreator::getItemLabel("+ Новий профіль", font_10x20));
  _menu->addItem(new_item);

  MenuItem* rx_item = WidgetCreator::getMenuItem(ID_PROF_RECEIVE);
  rx_item->setLabel(WidgetCreator::getItemLabel("+ Отримати по WiFi", font_10x20));
  _menu->addItem(rx_item);

  _profile_names = WtProfileStore::listProfiles();
  for (size_t i{0u}; i < _profile_names.size(); ++i)
  {
    const bool is_active = _has_active_profile && _profile_names[i].equals(_active_profile.name);
    String title = is_active ? "* " : "  ";
    title += _profile_names[i];

    MenuItem* item = WidgetCreator::getMenuItem(static_cast<uint16_t>(ID_PROF_FIRST_ITEM + i));
    Label* lbl = WidgetCreator::getItemLabel(title, font_10x20);
    if (is_active)
      lbl->setTextColor(THEME_SUCCESS);
    item->setLabel(lbl);
    _menu->addItem(item);
  }

  _scrollbar->setMax(_menu->getSize());
  addFooterHint(STR_HINT_LIST);
}

void LoraWtContext::handleProfilesState()
{
  if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
    return;
  }

  if (_input.isHolded(BTN_UP))
  {
    _menu->focusUp();
    _scrollbar->scrollUp();
  }
  else if (_input.isHolded(BTN_DOWN))
  {
    _menu->focusDown();
    _scrollbar->scrollDown();
  }
  else if (_input.isReleased(BTN_R_DOWN))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id >= ID_PROF_FIRST_ITEM)
    {
      const size_t idx = static_cast<size_t>(id - ID_PROF_FIRST_ITEM);
      if (idx < _profile_names.size())
      {
        _selected_profile_name = _profile_names[idx];
        showProfileContextMenu();
      }
    }
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t id = _menu->getCurrItemID();
    if (id == ID_PROF_NEW)
    {
      _edit_profile = WtProfile{};
      generateAes256Key(_edit_profile.key);
      _edit_original_name.clear();
      showProfileEditScreen(EDIT_NEW);
    }
    else if (id == ID_PROF_RECEIVE)
    {
      showTextInputScreen(INPUT_WIFI_PASSWORD, "Пароль WiFi (8+)", "");
    }
    else if (id >= ID_PROF_FIRST_ITEM)
    {
      const size_t idx = static_cast<size_t>(id - ID_PROF_FIRST_ITEM);
      if (idx < _profile_names.size())
      {
        _selected_profile_name = _profile_names[idx];
        showProfileContextMenu();
      }
    }
  }
}

void LoraWtContext::showProfileContextMenu()
{
  _state_handler = &LoraWtContext::handleProfileContextMenuState;

  _ctx_menu = WidgetCreator::getContextMenu(ID_CTX_MENU);
  const uint16_t menu_w = UI_WIDTH - SAFE_X * 4;
  const uint16_t menu_h = 165u;
  _ctx_menu->setWidth(menu_w);
  _ctx_menu->setHeight(menu_h);
  _ctx_menu->setItemHeight((menu_h - 6u) / 5u);
  _ctx_menu->setPos((UI_WIDTH - menu_w) / 2u, (UI_HEIGHT - menu_h) / 2u);

  auto addCtx = [this](uint16_t id, const char* title)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    item->setLabel(WidgetCreator::getItemLabel(title, font_10x20));
    _ctx_menu->addItem(item);
  };

  addCtx(ID_CTX_APPLY, "Застосувати");
  addCtx(ID_CTX_EDIT, "Редагувати");
  addCtx(ID_CTX_DUPLICATE, "Дублювати");
  addCtx(ID_CTX_SHARE, "Поділитися");
  addCtx(ID_CTX_DELETE, "Видалити");

  getLayout()->addWidget(_ctx_menu);
}

void LoraWtContext::handleProfileContextMenuState()
{
  if (_input.isReleased(BTN_BACK))
  {
    hideContextMenu();
    _state_handler = &LoraWtContext::handleProfilesState;
    return;
  }

  if (_input.isHolded(BTN_UP))
  {
    _ctx_menu->focusUp();
  }
  else if (_input.isHolded(BTN_DOWN))
  {
    _ctx_menu->focusDown();
  }
  else if (_input.isReleased(BTN_OK))
  {
    const uint16_t id = _ctx_menu->getCurrItemID();
    hideContextMenu();

    WtProfile loaded{};
    if (id != ID_CTX_DELETE && !WtProfileStore::load(_selected_profile_name, loaded))
    {
      showToast(STR_FAIL);
      showProfilesScreen();
      return;
    }

    if (id == ID_CTX_APPLY)
    {
      applyActiveProfile(loaded);
      showToast("Профіль застосовано");
      showMainScreen();
    }
    else if (id == ID_CTX_EDIT)
    {
      _edit_profile = loaded;
      _edit_original_name = loaded.name;
      showProfileEditScreen(EDIT_EXISTING);
    }
    else if (id == ID_CTX_DUPLICATE)
    {
      _edit_profile = loaded;
      String dup_name = loaded.name;
      if (dup_name.length() > MAX_TEXT_INPUT_LEN - 2u)
        dup_name.remove(MAX_TEXT_INPUT_LEN - 2u);
      dup_name += "_2";
      _edit_profile.name = dup_name;
      _edit_original_name.clear();
      showProfileEditScreen(EDIT_DUPLICATE);
    }
    else if (id == ID_CTX_SHARE)
    {
      showShareScreen(_selected_profile_name);
    }
    else if (id == ID_CTX_DELETE)
    {
      if (WtProfileStore::remove(_selected_profile_name))
      {
        if (_has_active_profile && _active_profile.name.equals(_selected_profile_name))
        {
          _has_active_profile = false;
          _active_profile = WtProfile{};
          WtProfileStore::saveActiveProfileName("");
          requestClearActiveProfile();
        }
        showToast("Видалено");
      }
      else
      {
        showToast(STR_FAIL);
      }

      showProfilesScreen();
    }
  }
}

// -----------------------------------------------------------------------------
// Створення / редагування / дублювання профілю
// -----------------------------------------------------------------------------

void LoraWtContext::showProfileEditScreen(ProfileEditMode mode)
{
  clearScreenPtrs();
  _edit_mode = mode;
  _item_editing = false;
  _state_handler = &LoraWtContext::handleProfileEditState;
  _in_main_screen = false;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  const char* title = "Новий профіль";
  if (mode == EDIT_EXISTING)
    title = "Редагувати профіль";
  else if (mode == EDIT_DUPLICATE)
    title = "Дублювати профіль";

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H - DISPLAY_PADDING);
  _menu->setItemHeight(_menu->getHeight() / EDIT_ITEMS_NUM - 2);
  _menu->setPos(DISPLAY_PADDING, HEADER_H + DISPLAY_PADDING);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_menu->getHeight());
  _scrollbar->setPos(_menu->getWidth() + _menu->getXPos(), _menu->getYPos());
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  const uint16_t item_ids[]{
      ID_EDIT_NAME, ID_EDIT_CHANNEL, ID_EDIT_RATE, ID_EDIT_POWER,
      ID_EDIT_CODEC, ID_EDIT_ENCRYPT, ID_EDIT_REGEN_KEY, ID_EDIT_SAVE};

  for (uint16_t id : item_ids)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    Label* lbl = WidgetCreator::getItemLabel("", font_unifont);
    if (id == ID_EDIT_SAVE)
      lbl->setTextColor(THEME_SUCCESS);
    item->setLabel(lbl);
    _menu->addItem(item);
  }

  _scrollbar->setMax(_menu->getSize());
  refreshProfileEditItems();
  addFooterHint(STR_HINT_EDIT);
}

void LoraWtContext::refreshProfileEditItems()
{
  if (!_menu)
    return;

  const WtModuleStatus st = getCachedStatus();
  auto setText = [this](uint16_t id, const String& txt)
  {
    IWidget* w = _menu->getWidgetByID(id);
    if (w)
      w->castTo<MenuItem>()->setText(txt);
  };

  setText(ID_EDIT_NAME, String("Ім'я: ") + (_edit_profile.name.isEmpty() ? "<ввести>" : _edit_profile.name));

  char ch_buf[40];
  const String freq = formatFreqMhz(_edit_profile.channel, st.lora_type);
  snprintf(ch_buf, sizeof(ch_buf), "Канал: %u (%s)", _edit_profile.channel, freq.c_str());
  setText(ID_EDIT_CHANNEL, ch_buf);

  const bool rate_ok = WtProfileStore::isAirRateSufficient(
      _edit_profile.air_data_rate, _edit_profile.codec_mode, _edit_profile.encrypted);
  String rate_str = "Швидкість: ";
  rate_str += WtProfileStore::airRateToStr(_edit_profile.air_data_rate);
  if (!rate_ok)
    rate_str += " (!)";
  setText(ID_EDIT_RATE, rate_str);

  setText(ID_EDIT_POWER, String("Потужність: ") + WtProfileStore::txPowerToStr(_edit_profile.tx_power));
  setText(ID_EDIT_CODEC, String("Кодек: ") + WtProfileStore::codecModeToStr(_edit_profile.codec_mode));
  setText(ID_EDIT_ENCRYPT, _edit_profile.encrypted ? "Шифрування: AES-256" : "Шифрування: Відкритий");

  char key_buf[36];
  const uint32_t kid = calcKeyId(_edit_profile.key);
  snprintf(key_buf, sizeof(key_buf), "Новий ключ (ID:%08lX)", static_cast<unsigned long>(kid));
  setText(ID_EDIT_REGEN_KEY, key_buf);

  setText(ID_EDIT_SAVE, ">>> Зберегти профіль <<<");
}

void LoraWtContext::toggleEditSelection()
{
  _item_editing = !_item_editing;
  IWidget* curr = _menu->getCurrItem();
  if (curr)
    curr->castTo<MenuItem>()->getLabel()->setTextColor(_item_editing ? THEME_TEXT_ACCENT : THEME_TEXT);
}

void LoraWtContext::saveEditedProfile()
{
  if (!WtProfileStore::isValidName(_edit_profile.name))
  {
    showToast("Введіть ім'я профілю");
    return;
  }

  if (!WtProfileStore::save(_edit_profile))
  {
    showToast(STR_FAIL);
    return;
  }

  // Якщо профіль перейменовано під час редагування, видаляємо старий файл
  if (_edit_mode == EDIT_EXISTING && !_edit_original_name.isEmpty() &&
      !_edit_original_name.equals(_edit_profile.name))
  {
    WtProfileStore::remove(_edit_original_name);
    if (_has_active_profile && _active_profile.name.equals(_edit_original_name))
      applyActiveProfile(_edit_profile);
  }
  else if (_has_active_profile && _active_profile.name.equals(_edit_profile.name))
  {
    applyActiveProfile(_edit_profile);
  }

  showToast("Збережено");
  showProfilesScreen();
}

void LoraWtContext::handleProfileEditState()
{
  if (_input.isReleased(BTN_BACK))
  {
    if (_item_editing)
      toggleEditSelection();
    else
      showProfilesScreen();
    return;
  }

  const uint16_t id = _menu->getCurrItemID();

  if (_input.isReleased(BTN_OK))
  {
    if (id == ID_EDIT_NAME)
    {
      showTextInputScreen(INPUT_PROFILE_NAME, "Ім'я профілю", _edit_profile.name);
      return;
    }

    if (id == ID_EDIT_ENCRYPT)
    {
      _edit_profile.encrypted = !_edit_profile.encrypted;
      refreshProfileEditItems();
      return;
    }

    if (id == ID_EDIT_REGEN_KEY)
    {
      generateAes256Key(_edit_profile.key);
      refreshProfileEditItems();
      showToast("Ключ оновлено");
      return;
    }

    if (id == ID_EDIT_SAVE)
    {
      saveEditedProfile();
      return;
    }

    toggleEditSelection();
    return;
  }

  if (!_item_editing)
  {
    if (_input.isHolded(BTN_UP))
    {
      _menu->focusUp();
      _scrollbar->scrollUp();
    }
    else if (_input.isHolded(BTN_DOWN))
    {
      _menu->focusDown();
      _scrollbar->scrollDown();
    }
    return;
  }

  const bool fwd = _input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT);
  const bool bwd = !fwd && (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT));
  if (!fwd && !bwd)
    return;

  const WtModuleStatus st = getCachedStatus();
  const uint8_t max_ch = st.connected ? st.max_channel : 83u;
  const uint8_t min_rate = st.connected ? st.min_air_rate : 0u;
  const uint8_t max_rate = st.connected ? st.max_air_rate : 7u;

  if (id == ID_EDIT_CHANNEL)
  {
    if (fwd)
      _edit_profile.channel = (_edit_profile.channel >= max_ch) ? 0u : static_cast<uint8_t>(_edit_profile.channel + 1u);
    else
      _edit_profile.channel = (_edit_profile.channel == 0u) ? max_ch : static_cast<uint8_t>(_edit_profile.channel - 1u);
  }
  else if (id == ID_EDIT_RATE)
  {
    if (fwd)
      _edit_profile.air_data_rate = (_edit_profile.air_data_rate >= max_rate) ? min_rate : static_cast<uint8_t>(_edit_profile.air_data_rate + 1u);
    else
      _edit_profile.air_data_rate = (_edit_profile.air_data_rate <= min_rate) ? max_rate : static_cast<uint8_t>(_edit_profile.air_data_rate - 1u);
  }
  else if (id == ID_EDIT_POWER)
  {
    if (fwd)
      _edit_profile.tx_power = (_edit_profile.tx_power >= 3u) ? 0u : static_cast<uint8_t>(_edit_profile.tx_power + 1u);
    else
      _edit_profile.tx_power = (_edit_profile.tx_power == 0u) ? 3u : static_cast<uint8_t>(_edit_profile.tx_power - 1u);
  }
  else if (id == ID_EDIT_CODEC)
  {
    uint8_t m = static_cast<uint8_t>(_edit_profile.codec_mode);
    if (fwd)
      m = (m + 1u >= CODEC_MODE_COUNT) ? 0u : static_cast<uint8_t>(m + 1u);
    else
      m = (m == 0u) ? static_cast<uint8_t>(CODEC_MODE_COUNT - 1u) : static_cast<uint8_t>(m - 1u);
    _edit_profile.codec_mode = static_cast<CodecMode>(m);
  }

  refreshProfileEditItems();
}

// -----------------------------------------------------------------------------
// Обмін профілями по Wi-Fi (Поділитися / Отримати)
// -----------------------------------------------------------------------------

void LoraWtContext::showShareScreen(const String& profile_name)
{
  clearScreenPtrs();
  _in_main_screen = false;
  const String path = WtProfileStore::buildPath(profile_name);
  if (!_transfer.startShare(path))
  {
    showToast("Помилка запуску AP");
    showProfilesScreen();
    return;
  }

  _state_handler = &LoraWtContext::handleShareState;

  String status = "Пароль: ";
  status += _transfer.getSharePassword();

  String sub = "SSID: ";
  sub += WtProfileTransfer::getApSsid();
  sub += "\nПрофіль: ";
  sub += profile_name;
  sub += "\nМін. потужність Wi-Fi";

  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(
      STR_SHARE_TITLE, status.c_str(), sub.c_str(), STR_HINT_SHARE, THEME_SUCCESS, &widgets);
  setLayout(layout);
}

void LoraWtContext::handleShareState()
{
  if (_input.isReleased(BTN_BACK))
  {
    _transfer.stop();
    showProfilesScreen();
  }
}

void LoraWtContext::showReceiveWaitScreen()
{
  clearScreenPtrs();
  _in_main_screen = false;
  _state_handler = &LoraWtContext::handleReceiveWaitState;
  _last_rx_ui_state = WtProfileTransfer::RX_IDLE;

  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(
      STR_RECEIVE_TITLE, "Підключення...", "SSID: PixelerWT\nМін. потужність Wi-Fi",
      "BACK: скасувати", THEME_FOCUS_BORDER, &widgets);
  _card_status_lbl = widgets.status;
  _card_sub_lbl = widgets.subtitle;
  setLayout(layout);
}

void LoraWtContext::handleReceiveWaitState()
{
  if (_input.isReleased(BTN_BACK))
  {
    _transfer.stop();
    showProfilesScreen();
    return;
  }

  const WtProfileTransfer::ReceiveState st = _transfer.getReceiveState();
  if (st == _last_rx_ui_state)
    return;

  _last_rx_ui_state = st;

  if (st == WtProfileTransfer::RX_DOWNLOADING)
  {
    if (_card_status_lbl)
      _card_status_lbl->setText("Завантаження...");
  }
  else if (st == WtProfileTransfer::RX_SUCCESS)
  {
    _edit_profile = _transfer.getReceivedProfile();
    _edit_profile.name.clear();
    _transfer.stop();
    showTextInputScreen(INPUT_RECEIVED_NAME, "Ім'я нового профілю", "");
  }
  else if (st == WtProfileTransfer::RX_FAILED)
  {
    if (_card_status_lbl)
    {
      _card_status_lbl->setText("Помилка");
      _card_status_lbl->setTextColor(THEME_ERROR);
    }
    if (_card_sub_lbl)
      _card_sub_lbl->setText(_transfer.getLastError());
  }
}

// -----------------------------------------------------------------------------
// Введення тексту (ім'я профілю / пароль Wi-Fi)
// -----------------------------------------------------------------------------

void LoraWtContext::showTextInputScreen(TextInputPurpose purpose, const char* title, const String& initial_text)
{
  clearScreenPtrs();
  _input_purpose = purpose;
  _in_main_screen = false;
  _state_handler = &LoraWtContext::handleTextInputState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, title);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _textbox = new TextBox(ID_TEXTBOX);
  _textbox->setHintColor(THEME_INPUT_HINT);
  _textbox->setHPadding(5);
  _textbox->setWidth(UI_WIDTH - SAFE_X * 2);
  _textbox->setHeight(36);
  _textbox->setBackColor(THEME_INPUT_BACK);
  _textbox->setTextColor(THEME_INPUT_TEXT);
  _textbox->setFont(font_10x20);
  _textbox->setCornerRadius(3);
  _textbox->setPos(SAFE_X, HEADER_H + DISPLAY_PADDING);
  _textbox->setText(initial_text);
  layout->addWidget(_textbox);

  _keyboard = _input_keyboard.createDialog(ID_KEYBOARD, false);
  layout->addWidget(_keyboard);
  _keyboard->setPos(0, _textbox->getBottomYPos() + 5);
}

void LoraWtContext::handleTextInputState()
{
  const KeyboardAdapter::Action act = _input_keyboard.handleDialog(*_keyboard, *_textbox);
  if (act == KeyboardAdapter::Action::CANCEL)
  {
    if (_input_purpose == INPUT_PROFILE_NAME)
      showProfileEditScreen(_edit_mode);
    else
      showProfilesScreen();
    return;
  }

  if (act != KeyboardAdapter::Action::SUBMIT)
    return;

  String val = _textbox->getText();
  val.trim();

  if (_input_purpose == INPUT_PROFILE_NAME)
  {
    if (!WtProfileStore::isValidName(val))
    {
      showToast("Некоректне ім'я");
      return;
    }

    _edit_profile.name = val;
    showProfileEditScreen(_edit_mode);
  }
  else if (_input_purpose == INPUT_RECEIVED_NAME)
  {
    if (!WtProfileStore::isValidName(val))
    {
      showToast("Некоректне ім'я");
      return;
    }

    _edit_profile.name = val;
    if (WtProfileStore::save(_edit_profile))
    {
      if (_has_active_profile && _active_profile.name.equals(_edit_profile.name))
        applyActiveProfile(_edit_profile);
      showToast("Профіль збережено");
    }
    else
    {
      showToast(STR_FAIL);
    }

    showProfilesScreen();
  }
  else if (_input_purpose == INPUT_WIFI_PASSWORD)
  {
    if (val.length() < 8u)
    {
      showToast("Мінімум 8 символів");
      return;
    }

    showReceiveWaitScreen();
    _transfer.startReceive(val);
  }
}

// -----------------------------------------------------------------------------
// Персональні налаштування декодера звуку
// -----------------------------------------------------------------------------

void LoraWtContext::showDecoderSettingsScreen()
{
  clearScreenPtrs();
  _in_main_screen = false;
  _item_editing = false;
  _decoder_changed = false;
  _state_handler = &LoraWtContext::handleDecoderSettingsState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_DECODER_TITLE);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - SCROLLBAR_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H - DISPLAY_PADDING);
  _menu->setItemHeight(_menu->getHeight() / EDIT_ITEMS_NUM - 2);
  _menu->setPos(DISPLAY_PADDING, HEADER_H + DISPLAY_PADDING);

  _scrollbar = new ScrollBar(ID_SCROLLBAR);
  _scrollbar->setSliderColor(THEME_SCROLLBAR_SLIDER);
  layout->addWidget(_scrollbar);
  _scrollbar->setWidth(SCROLLBAR_WIDTH);
  _scrollbar->setHeight(_menu->getHeight());
  _scrollbar->setPos(_menu->getWidth() + _menu->getXPos(), _menu->getYPos());
  _scrollbar->setBackColor(COLOR_MAIN_BACK);

  const uint16_t ids[]{
      ID_DEC_POST_FILTER, ID_DEC_BASS_BOOST, ID_DEC_BETA,
      ID_DEC_GAMMA, ID_DEC_VOLUME, ID_DEC_OUT_LPF};

  for (uint16_t id : ids)
  {
    MenuItem* item = WidgetCreator::getMenuItem(id);
    item->setLabel(WidgetCreator::getItemLabel("", font_unifont));
    _menu->addItem(item);
  }

  _scrollbar->setMax(_menu->getSize());
  refreshDecoderItems();
  addFooterHint(STR_HINT_SAVE_BACK);
}

void LoraWtContext::refreshDecoderItems()
{
  if (!_menu)
    return;

  auto setText = [this](uint16_t id, const String& txt)
  {
    IWidget* w = _menu->getWidgetByID(id);
    if (w)
      w->castTo<MenuItem>()->setText(txt);
  };

  setText(ID_DEC_POST_FILTER, _decoder_settings.lpc_post_filter ? "LPC фільтр: Увімк" : "LPC фільтр: Вимк");
  setText(ID_DEC_BASS_BOOST, _decoder_settings.bass_boost ? "Підсил. басів: Увімк" : "Підсил. басів: Вимк");

  char buf[32];
  snprintf(buf, sizeof(buf), "LPC Beta: %.2f", _decoder_settings.lpc_beta);
  setText(ID_DEC_BETA, buf);

  snprintf(buf, sizeof(buf), "LPC Gamma: %.2f", _decoder_settings.lpc_gamma);
  setText(ID_DEC_GAMMA, buf);

  snprintf(buf, sizeof(buf), "Гучність: %+d дБ", static_cast<int>(_decoder_settings.volume_db));
  setText(ID_DEC_VOLUME, buf);

  setText(ID_DEC_OUT_LPF, _decoder_settings.output_lpf ? "Фільтр ВЧ: Увімк" : "Фільтр ВЧ: Вимк");
}

void LoraWtContext::handleDecoderSettingsState()
{
  if (_input.isReleased(BTN_BACK))
  {
    if (_item_editing)
    {
      toggleEditSelection();
      return;
    }

    if (_decoder_changed)
    {
      WtProfileStore::saveDecoderSettings(_decoder_settings);
      _decoder_changed = false;
    }

    showMainScreen();
    return;
  }

  const uint16_t id = _menu->getCurrItemID();

  if (_input.isReleased(BTN_OK))
  {
    if (id == ID_DEC_POST_FILTER)
    {
      _decoder_settings.lpc_post_filter = !_decoder_settings.lpc_post_filter;
      _decoder_changed = true;
      pushDecoderSettingsToWorker();
      refreshDecoderItems();
    }
    else if (id == ID_DEC_BASS_BOOST)
    {
      _decoder_settings.bass_boost = !_decoder_settings.bass_boost;
      _decoder_changed = true;
      pushDecoderSettingsToWorker();
      refreshDecoderItems();
    }
    else if (id == ID_DEC_OUT_LPF)
    {
      _decoder_settings.output_lpf = !_decoder_settings.output_lpf;
      _decoder_changed = true;
      pushDecoderSettingsToWorker();
      refreshDecoderItems();
    }
    else
    {
      toggleEditSelection();
    }
    return;
  }

  if (!_item_editing)
  {
    if (_input.isHolded(BTN_UP))
    {
      _menu->focusUp();
      _scrollbar->scrollUp();
    }
    else if (_input.isHolded(BTN_DOWN))
    {
      _menu->focusDown();
      _scrollbar->scrollDown();
    }
    return;
  }

  const bool fwd = _input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT);
  const bool bwd = !fwd && (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT));
  if (!fwd && !bwd)
    return;

  if (id == ID_DEC_BETA)
  {
    _decoder_settings.lpc_beta += fwd ? 0.05f : -0.05f;
    if (_decoder_settings.lpc_beta < 0.0f)
      _decoder_settings.lpc_beta = 0.0f;
    else if (_decoder_settings.lpc_beta > 1.0f)
      _decoder_settings.lpc_beta = 1.0f;
  }
  else if (id == ID_DEC_GAMMA)
  {
    _decoder_settings.lpc_gamma += fwd ? 0.05f : -0.05f;
    if (_decoder_settings.lpc_gamma < 0.0f)
      _decoder_settings.lpc_gamma = 0.0f;
    else if (_decoder_settings.lpc_gamma > 1.0f)
      _decoder_settings.lpc_gamma = 1.0f;
  }
  else if (id == ID_DEC_VOLUME)
  {
    _decoder_settings.volume_db = static_cast<int16_t>(_decoder_settings.volume_db + (fwd ? 1 : -1));
    if (_decoder_settings.volume_db < -12)
      _decoder_settings.volume_db = -12;
    else if (_decoder_settings.volume_db > 12)
      _decoder_settings.volume_db = 12;
  }

  _decoder_changed = true;
  pushDecoderSettingsToWorker();
  refreshDecoderItems();
}

// -----------------------------------------------------------------------------
// Налаштування I2C та піна INT (за прикладом BattChargerContext)
// -----------------------------------------------------------------------------

void LoraWtContext::showI2cSettingsScreen()
{
  clearScreenPtrs();
  _in_main_screen = false;
  _item_editing = false;
  _i2c_changed = false;
  _edit_i2c_cfg = _i2c_cfg;
  _state_handler = &LoraWtContext::handleI2cSettingsState;

  EmptyLayout* layout = WidgetCreator::getEmptyLayout();
  setLayout(layout);

  Label* header = WidgetCreator::getWindowHeader(ID_HEADER_LBL, STR_I2C_TITLE);
  header->setPos(SAFE_X, 0);
  header->setWidth(UI_WIDTH - SAFE_X * 2);
  header->setHeight(HEADER_H);
  layout->addWidget(header);

  _menu = new FixedMenu(ID_MENU);
  layout->addWidget(_menu);
  _menu->setBackColor(COLOR_MAIN_BACK);
  _menu->setWidth(UI_WIDTH - DISPLAY_PADDING * 2);
  _menu->setHeight(UI_HEIGHT - HEADER_H - FOOTER_H);
  _menu->setItemHeight((_menu->getHeight() - 2) / 4u);
  _menu->setPos(DISPLAY_PADDING, HEADER_H);
  _menu->setLooped(true);

  _menu->addItem(createSpinItem(ID_I2C_PORT, "Порт I2C", 0.0f, 1.0f, _edit_i2c_cfg.port));
  _menu->addItem(createSpinItem(ID_I2C_SDA, "SDA GPIO", 0.0f, MAX_GPIO_PIN, _edit_i2c_cfg.sda));
  _menu->addItem(createSpinItem(ID_I2C_SCL, "SCL GPIO", 0.0f, MAX_GPIO_PIN, _edit_i2c_cfg.scl));
  _menu->addItem(createSpinItem(ID_I2C_INT, "INT GPIO", 0.0f, MAX_GPIO_PIN, _edit_i2c_cfg.int_pin));

  addFooterHint(STR_HINT_SAVE_BACK);
}

void LoraWtContext::handleI2cSettingsState()
{
  if (_input.isReleased(BTN_BACK))
  {
    if (_item_editing)
    {
      _item_editing = false;
      SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
      item->getLabel()->setTextColor(THEME_TEXT);
      item->getSpin()->setTextColor(THEME_TEXT);
      return;
    }

    if (_i2c_changed)
    {
      stopWorker();
      _i2c_cfg = _edit_i2c_cfg;
      WtModuleLink::saveI2cConfig(_i2c_cfg);
      _i2c_changed = false;
      initHardware();
    }

    showMainScreen();
    return;
  }

  if (_input.isReleased(BTN_OK))
  {
    _item_editing = !_item_editing;
    const uint16_t color = _item_editing ? THEME_TEXT_ACCENT : THEME_TEXT;
    SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
    item->getLabel()->setTextColor(color);
    item->getSpin()->setTextColor(color);
    return;
  }

  if (!_item_editing)
  {
    if (_input.isHolded(BTN_UP))
      _menu->focusUp();
    else if (_input.isHolded(BTN_DOWN))
      _menu->focusDown();
    return;
  }

  const bool fwd = _input.isHolded(BTN_UP) || _input.isHolded(BTN_RIGHT);
  const bool bwd = !fwd && (_input.isHolded(BTN_DOWN) || _input.isHolded(BTN_LEFT));
  if (!fwd && !bwd)
    return;

  SpinItem* item = _menu->getCurrItem()->castTo<SpinItem>();
  const uint16_t id = item->getID();

  if (id == ID_I2C_PORT)
  {
    _edit_i2c_cfg.port = (_edit_i2c_cfg.port == 0u) ? 1u : 0u;
    item->setValue(_edit_i2c_cfg.port);
  }
  else if (id == ID_I2C_SDA)
  {
    stepGpioPin(_edit_i2c_cfg.sda, fwd, _edit_i2c_cfg.scl, _edit_i2c_cfg.int_pin);
    item->setValue(_edit_i2c_cfg.sda);
  }
  else if (id == ID_I2C_SCL)
  {
    stepGpioPin(_edit_i2c_cfg.scl, fwd, _edit_i2c_cfg.sda, _edit_i2c_cfg.int_pin);
    item->setValue(_edit_i2c_cfg.scl);
  }
  else if (id == ID_I2C_INT)
  {
    stepGpioPin(_edit_i2c_cfg.int_pin, fwd, _edit_i2c_cfg.sda, _edit_i2c_cfg.scl);
    item->setValue(_edit_i2c_cfg.int_pin);
  }

  _i2c_changed = true;
}

// -----------------------------------------------------------------------------
// Базова інструкція користувача
// -----------------------------------------------------------------------------

void LoraWtContext::showHelpScreen()
{
  clearScreenPtrs();
  _in_main_screen = false;
  _help_page = 0u;
  _state_handler = &LoraWtContext::handleHelpState;

  WidgetCreator::StatusCardWidgets widgets{};
  EmptyLayout* layout = WidgetCreator::createStatusCardLayout(
      STR_HELP_TITLE, HELP_TITLES[0], HELP_BODIES[0], STR_HINT_HELP, THEME_FOCUS_BORDER, &widgets);
  _card_status_lbl = widgets.status;
  _card_sub_lbl = widgets.subtitle;
  setLayout(layout);
}

void LoraWtContext::renderHelpPage()
{
  if (_card_status_lbl)
    _card_status_lbl->setText(HELP_TITLES[_help_page]);

  if (_card_sub_lbl)
    _card_sub_lbl->setText(HELP_BODIES[_help_page]);
}

void LoraWtContext::handleHelpState()
{
  if (_input.isReleased(BTN_BACK))
  {
    showMainScreen();
    return;
  }

  if (_input.isReleased(BTN_RIGHT) || _input.isReleased(BTN_DOWN) || _input.isReleased(BTN_OK))
  {
    _help_page = (_help_page + 1u >= HELP_PAGE_COUNT) ? 0u : static_cast<uint8_t>(_help_page + 1u);
    renderHelpPage();
  }
  else if (_input.isReleased(BTN_LEFT) || _input.isReleased(BTN_UP))
  {
    _help_page = (_help_page == 0u) ? static_cast<uint8_t>(HELP_PAGE_COUNT - 1u) : static_cast<uint8_t>(_help_page - 1u);
    renderHelpPage();
  }
}
