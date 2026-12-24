#pragma once

#include <cstring>
#include <string_view>
#include <vector>

#include "JarArchive.h"
#include "Diagnostics.h"
#include "config/config.hpp"

namespace pixeler::jme
{
  enum class Kind : uint8_t
  {
    EMPTY,
    INT,
    LONG_HIGH,
    DOUBLE_HIGH,
    WIDE_LOW,
    NIL,
    OBJECT,
    DEVICE,
    PEN,
    ARRAY,
    STRING,
    IMAGE,
    CLASS,
    FONT
  };

  struct Slot
  {
    uint32_t bits;
    Kind kind;
  };

  struct LoadedClass;

  struct ImageData
  {
    uint16_t* pixels;
    uint16_t width;
    uint16_t height;
    bool writable;
    bool opaque;
  };

  struct ClipRect
  {
    uint16_t left;
    uint16_t top;
    uint16_t right;
    uint16_t bottom;

    /** @brief Чи порожня область.
     *
     * @return true для порожньої області, false за наявності пікселів.
     */
    bool empty() const
    {
      return left >= right || top >= bottom;
    }
  };

  struct GraphicsState
  {
    Slot buffer;
    uint32_t rgb;
    uint32_t translate_x;
    uint32_t translate_y;
    ClipRect clip;
    uint8_t font{0};
    uint8_t stroke_style{0};
    uint8_t alpha{255};
  };

  class Heap
  {
  public:
    /**
     * @brief Задає межу даних об'єктів і масивів без попереднього виділення.
     *
     * @param limit_bytes Ліміт у байтах або нуль для стандартного значення.
     */
    explicit Heap(uint32_t limit_bytes);
    ~Heap();

    /**
     * @brief Повертає межу даних Java-купи.
     *
     * @return Максимальна кількість байтів даних купи.
     */
    uint32_t getLimitBytes() const;

    /**
     * @brief Повертає невикористану частину ліміту Java-купи.
     *
     * @return Кількість байтів, які залишилися в межах ліміту.
     */
    uint32_t getFreeBytes() const;

    /**
     * @brief Виводить причину відмови та використання купи після невдалого виділення.
     *
     * @param count Кількість елементів або полів.
     * @param stride Розмір елемента або поля в байтах.
     */
    void logAllocationFailure(uint32_t count, uint8_t stride) const;

#if JME_DIAGNOSTICS_ENABLED
    /** @brief Виводить і скидає статистику виділення та звільнення Java-купи. */
    void logDiagnostics();
#endif

    /**
     * @brief Створює нульовий масив примітивів у PSRAM.
     *
     * @param type Операнд інструкції newarray.
     * @param length Кількість елементів.
     * @return Посилання на масив або порожній слот за помилки.
     */
    Slot allocate(uint8_t type, uint32_t length);

    /**
     * @brief Створює вкладені масиви до заданої глибини без рекурсії.
     *
     * @param type Перевірений дескриптор масиву.
     * @param sizes Розміри від зовнішнього до внутрішнього.
     * @param dimensions Кількість заданих вимірів.
     * @return Корінь масиву або порожній слот за нестачі пам'яті.
     */
    Slot allocateMulti(std::string_view type, const Slot* sizes, uint8_t dimensions);

    /**
     * @brief Декодує рядок, інтернуючи лише літерали завантажених класів.
     *
     * @param text Байти UTF-8.
     * @param modified Чи використано кодування Java Modified UTF-8.
     * @param literal Чи належать байти таблиці констант на весь час роботи VM.
     * @return Рядок або порожній слот за помилки кодування чи нестачі пам'яті.
     */
    Slot decodeString(std::string_view text, bool modified, bool literal = false);

    /**
     * @brief Виділяє рядок UTF-16 з власним буфером.
     *
     * @param length Кількість кодових одиниць.
     * @return Посилання на рядок або порожній слот за нестачі пам'яті.
     */
    Slot allocateString(uint32_t length);

    /**
     * @brief Передає дані рядка конструктору зі збереженням ідентичності об'єкта.
     *
     * @param target Посилання, створене new.
     * @param source Новий тимчасовий рядок.
     * @return true після ініціалізації, false для хибного одержувача.
     */
    bool initString(Slot target, Slot source);

    /**
     * @brief Отримує сховище char[] або нового рядка для заповнення.
     *
     * @param ref Масив чи рядок.
     * @param[out] length Кількість кодових одиниць.
     * @return Буфер або nullptr для хибного типу.
     */
    char16_t* chars(Slot ref, uint32_t& length);

    /**
     * @brief Отримує буфер byte[].
     *
     * @param ref Масив байтів.
     * @param[out] length Кількість байтів.
     * @return Буфер або nullptr для хибного типу.
     */
    uint8_t* bytes(Slot ref, uint32_t& length);

    /**
     * @brief Отримує буфер int[] для читання.
     *
     * @param ref Масив цілих чисел.
     * @param[out] length Кількість елементів.
     * @return Буфер або nullptr для хибного типу.
     */
    const uint32_t* integers(Slot ref, uint32_t& length) const;

    /**
     * @brief Отримує буфер int[] для запису.
     *
     * @param ref Масив цілих чисел.
     * @param[out] length Кількість елементів.
     * @return Буфер або nullptr для хибного типу.
     */
    uint32_t* integers(Slot ref, uint32_t& length);

    /**
     * @brief Передає буфер ресурсу в купу без дублювання даних.
     *
     * @param[in,out] resource Дані JAR, зберігаються при відмові.
     * @return Масив byte[] або порожній слот за нестачі пам'яті.
     */
    Slot adoptBytes(Resource& resource);

    /**
     * @brief Надає кодові одиниці Java String.
     *
     * @param ref Посилання на рядок.
     * @return Подання UTF-16 або порожнє подання для хибного посилання.
     */
    std::u16string_view stringValue(Slot ref) const;

    /**
     * @brief Резервує буфер зображення RGB565 у межах купи.
     *
     * @param width Ширина зображення.
     * @param height Висота зображення.
     * @param writable Дозволити малювання й заповнити білим.
     * @param opaque Чи всі пікселі непрозорі.
     * @return Посилання Image або порожній слот за помилки.
     */
    Slot allocateImage(uint16_t width, uint16_t height, bool writable, bool opaque);

    /**
     * @brief Отримує пікселі та розміри Image.
     *
     * @param ref Посилання Java.
     * @return Подання зображення або порожня структура за хибного посилання.
     */
    ImageData image(Slot ref) const;

    /**
     * @brief Створює незалежний стан Graphics для Image або GameCanvas.
     *
     * @param buffer Змінюване зображення RGB565.
     * @return Посилання Graphics або порожній слот за нестачі пам'яті.
     */
    Slot allocateGraphics(Slot buffer);

    /**
     * @brief Знаходить стан об'єкта Graphics.
     *
     * @param ref Посилання Graphics.
     * @return Стан або nullptr за хибного посилання.
     */
    GraphicsState* graphics(Slot ref);

    /**
     * @brief Виділяє поля об'єкта або елементи масиву посилань.
     *
     * @param owner Клас об'єкта або nullptr для масиву.
     * @param component Ім'я класу елементів масиву, порожнє для об'єкта.
     * @param count Кількість слотів.
     * @return Посилання або порожній слот за помилки.
     */
    Slot allocateSlots(const LoadedClass* owner, std::string_view component, uint32_t count);

    /**
     * @brief Надає сховище масиву посилань.
     *
     * @param ref Посилання на масив.
     * @param[out] capacity Кількість слотів у масиві.
     * @return Елементи або nullptr для несумісного масиву.
     */
    Slot* references(Slot ref, uint32_t& capacity);

    /**
     * @brief Визначає фактичний клас екземпляра.
     *
     * @param ref Посилання Java.
     * @return Клас або nullptr для значення, що не є об'єктом у купі.
     */
    const LoadedClass* classOf(Slot ref) const;

    /**
     * @brief Знаходить поле за зміщенням у повному наборі полів екземпляра.
     *
     * @param ref Посилання на екземпляр.
     * @param index Індекс поля.
     * @return Слот або nullptr за помилки.
     */
    Slot* field(Slot ref, uint32_t index);

    /**
     * @brief Повертає поле, якщо клас об'єкта збігається з перевіреним класом кешу.
     *
     * @param ref Посилання на об'єкт.
     * @param index Індекс поля.
     * @param owner Очікуваний клас об'єкта.
     * @return Адреса поля або nullptr, якщо посилання, клас чи індекс не збігаються.
     */
    Slot* cachedField(Slot ref, uint32_t index, const LoadedClass* owner);

    /**
     * @brief Повертає компонентний тип масиву посилань.
     *
     * @param ref Посилання Java.
     * @return Внутрішнє ім'я класу або порожнє подання.
     */
    std::string_view component(Slot ref) const;

    /**
     * @brief Визначає тип елемента масиву.
     *
     * @param ref Посилання Java.
     * @return Символ дескриптора елемента або нуль для хибного посилання.
     */
    char elementType(Slot ref) const;

    /**
     * @brief Виконує arraylength або доступ до елемента.
     *
     * @param opcode Код інструкції JVM.
     * @param[in,out] args Операнди від посилання на масив, результат замінює посилання.
     * @param count Кількість переданих операндів.
     * @return true за успіху, false за помилки типу, індексу чи посилання.
     */
    bool access(uint8_t opcode, Slot* args, uint16_t count);

    /**
     * @brief Швидко виконує доступ до елемента масиву примітивів або посилань.
     *
     * @param opcode Інструкція iaload/iastore/baload/bastore/caload/castore/saload/sastore/aaload/aastore.
     * @param[in,out] args Перевірена за кількістю послідовність операндів.
     * @return true після доступу, false якщо потрібна звичайна обробка помилки.
     */
    bool accessFast(uint8_t opcode, Slot* args);

    /**
     * @brief Повертає довжину масиву за посиланням.
     *
     * @param ref Посилання на масив.
     * @param[out] out Довжина масиву.
     * @return true для дійсного масиву, false інакше.
     */
    bool arrayLength(Slot ref, uint32_t& out) const;

    /**
     * @brief Копіює діапазон між сумісними масивами, включно з перекриттям.
     *
     * @param source Масив-джерело.
     * @param from Початковий індекс у джерелі.
     * @param target Масив-призначення.
     * @param to Початковий індекс у призначенні.
     * @param length Кількість елементів.
     * @return true після копіювання, false для несумісних типів або виходу за межі.
     */
    bool copy(Slot source, uint32_t from, Slot target, uint32_t to, uint32_t length);

    /**
     * @brief Додає корені до черги обходу об'єктів і масивів.
     *
     * @param slots Початок діапазону коренів.
     * @param count Кількість слотів у діапазоні.
     */
    void mark(const Slot* slots, uint32_t count);

    /**
     * @brief Обходить граф від коренів і звільняє недоступні записи.
     */
    void sweep();

  private:
    struct Entry
    {
      uint8_t* data{nullptr};
      const LoadedClass* owner{nullptr};
      std::string_view component;
      uint32_t length{0};
      uint16_t next{0};
      uint16_t width{0};
      char type{0};
      uint8_t stride{0};
      uint8_t slab_class{0};
      bool marked{false};
      bool writable{false};
      bool opaque{false};
    };
    /**
     * @brief Виділяє малий блок із пулу PSRAM відповідного класу розміру.
     *
     * @param cls Клас розміру (1..5).
     * @return Адреса блоку або nullptr за нестачі пам'яті.
     */
    uint8_t* allocateSlab(uint8_t cls);

    /**
     * @brief Повертає малий блок до списку вільних блоків пулу.
     *
     * @param ptr Адреса блоку.
     * @param cls Клас розміру (1..5).
     */
    void freeSlab(uint8_t* ptr, uint8_t cls);

    /**
     * @brief Резервує запис у таблиці посилань і нульовий буфер у PSRAM.
     *
     * @param type Тип елементів або O для об'єкта.
     * @param stride Розмір елемента у байтах.
     * @param length Кількість елементів.
     * @param resource Буфер для передачі у власність купи замість виділення нового.
     * @return Посилання або порожній слот за помилки.
     */
    Slot reserve(char type, uint8_t stride, uint32_t length, Resource* resource = nullptr);

    std::unique_ptr<Entry[], ReleaseBuffer> _entries;
    std::vector<std::unique_ptr<uint8_t[], ReleaseBuffer>> _slab_chunks;
    void* _slab_free[5]{};
    const uint32_t _LIMIT_BYTES;
    uint32_t _used{0};
    uint32_t _high_water{0};
    uint16_t _literal_cache[256]{};
    uint16_t _pending{0};
    uint16_t _free_head{0};
#if JME_DIAGNOSTICS_ENABLED
    Diagnostics::Heap _diagnostics;
#endif
  };

  inline const LoadedClass* Heap::classOf(Slot ref) const
  {
    return _entries && ref.kind == Kind::OBJECT && ref.bits < MAX_HEAP_ENTRIES ? _entries[ref.bits].owner : nullptr;
  }

  inline Slot* Heap::field(Slot ref, uint32_t index)
  {
    if (!_entries || ref.kind != Kind::OBJECT || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (!entry.owner || index >= entry.length) [[unlikely]]
      return nullptr;

    return reinterpret_cast<Slot*>(entry.data) + index;
  }

  inline Slot* Heap::cachedField(Slot ref, uint32_t index, const LoadedClass* owner)
  {
    if (!_entries || ref.kind != Kind::OBJECT || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return nullptr;

    const Entry& entry = _entries[ref.bits];
    if (entry.owner != owner || index >= entry.length) [[unlikely]]
      return nullptr;

    return reinterpret_cast<Slot*>(entry.data) + index;
  }

  inline bool Heap::arrayLength(Slot ref, uint32_t& out) const
  {
    if (!_entries || ref.kind != Kind::ARRAY || ref.bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return false;

    const Entry& array = _entries[ref.bits];
    if (array.owner || !array.type) [[unlikely]]
      return false;

    out = array.length;
    return true;
  }

  inline bool Heap::accessFast(uint8_t opcode, Slot* args)
  {
    if (!_entries || args[0].kind != Kind::ARRAY || args[0].bits >= MAX_HEAP_ENTRIES) [[unlikely]]
      return false;

    const Entry& array = _entries[args[0].bits];
    if (array.owner || args[1].kind != Kind::INT || args[1].bits >= array.length) [[unlikely]]
      return false;

    const bool store = opcode >= 0x4f;
    if (opcode == 0x32 || opcode == 0x53)
    {
      if (array.type != 'L' || (store && args[2].kind < Kind::NIL)) [[unlikely]]
        return false;

      Slot& value = reinterpret_cast<Slot*>(array.data)[args[1].bits];
      if (store)
        value = args[2];
      else
        args[0] = value;
      return true;
    }

    if (store && args[2].kind != Kind::INT) [[unlikely]]
      return false;

    if (opcode == 0x2e || opcode == 0x4f)
    {
      if (array.type != 'I') [[unlikely]]
        return false;

      uint8_t* element = array.data + args[1].bits * 4;
      if (store)
        std::memcpy(element, &args[2].bits, sizeof(uint32_t));
      else
      {
        uint32_t value;
        std::memcpy(&value, element, sizeof(value));
        args[0] = {value, Kind::INT};
      }
      return true;
    }

    if (opcode == 0x33 || opcode == 0x54)
    {
      if (array.type != 'B' && array.type != 'Z') [[unlikely]]
        return false;

      uint8_t* element = array.data + args[1].bits;
      if (store)
        *element = array.type == 'Z' ? args[2].bits & 1u : args[2].bits;
      else
        args[0] = {array.type == 'B' ? static_cast<uint32_t>(static_cast<int8_t>(*element)) : *element, Kind::INT};
      return true;
    }

    if (opcode == 0x34 || opcode == 0x55 || opcode == 0x35 || opcode == 0x56)
    {
      const bool is_char = opcode == 0x34 || opcode == 0x55;
      if (array.type != (is_char ? 'C' : 'S')) [[unlikely]]
        return false;

      uint8_t* element = array.data + args[1].bits * 2;
      if (store)
      {
        const uint16_t val = static_cast<uint16_t>(args[2].bits);
        std::memcpy(element, &val, sizeof(uint16_t));
      }
      else
      {
        uint16_t val;
        std::memcpy(&val, element, sizeof(uint16_t));
        args[0] = {is_char ? static_cast<uint32_t>(val) : static_cast<uint32_t>(static_cast<int16_t>(val)), Kind::INT};
      }
      return true;
    }

    return false;
  }
}  // namespace pixeler::jme
