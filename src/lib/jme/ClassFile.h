#pragma once

#include "config/config.hpp"

#if JME_ENABLED

#include <string_view>

#include "JarArchive.h"

namespace pixeler::jme
{
  struct MemberRef
  {
    std::string_view owner;
    std::string_view name;
    std::string_view descriptor;
  };

  struct FieldInfo
  {
    std::string_view name;
    std::string_view descriptor;
    uint16_t access;
    uint16_t constant;
  };

  struct MethodCode
  {
    const uint8_t* bytes{nullptr};
    uint32_t size{0};
    uint16_t max_stack{0};
    uint16_t max_locals{0};
    uint16_t access{0};
    bool declared{false};
  };

  class ClassFile
  {
  public:
    /**
     * @brief Знаходить і завантажує клас за внутрішнім ім'ям JVM.
     *
     * @param jar Відкритий архів застосунку.
     * @param name Ім'я без розширення .class.
     * @return true для завантаженого класу, false у разі помилки.
     */
    bool loadFrom(const JarArchive& jar, std::string_view name);

    /**
     * @brief Індексує клас CLDC та звіряє його внутрішнє ім'я.
     *
     * @param resource Вміст .class, володіння яким переходить до завантажувача.
     * @param name Ім'я класу у форматі package/Class.
     * @return true для підтримуваної структури класу, false у разі помилки.
     */
    bool load(Resource resource, const char* name);

    /**
     * @brief Шукає оголошений у класі метод за повною сигнатурою.
     *
     * @param name Ім'я методу.
     * @param descriptor Дескриптор параметрів і результату JVM.
     * @return Подання коду до наступного завантаження або порожнє подання за відсутності коду.
     */
    MethodCode findMethod(std::string_view name, std::string_view descriptor) const;

    /**
     * @brief Повертає внутрішнє ім'я завантаженого класу.
     *
     * @return Ім'я або порожнє подання до завантаження.
     */
    std::string_view getName() const;

    /**
     * @brief Повертає ім'я безпосереднього предка.
     *
     * @return Ім'я або порожнє подання за відсутності предка.
     */
    std::string_view getParent() const;

    /**
     * @brief Читає CONSTANT_Class без копіювання рядка.
     *
     * @param index Індекс константи.
     * @return Ім'я або порожнє подання для некоректного запису.
     */
    std::string_view className(uint16_t index) const;

    /**
     * @brief Розв'язує посилання на поле або метод у межах поточного класу.
     *
     * @param index Індекс посилання.
     * @param opcode Інструкція доступу до поля або виклику методу.
     * @return Власник, ім'я та дескриптор або порожній запис у разі помилки.
     */
    MemberRef memberRef(uint16_t index, uint8_t opcode) const;

    /**
     * @brief Перевіряє, чи оголошує клас заданий інтерфейс.
     *
     * @param name Внутрішнє ім'я інтерфейсу.
     * @return true для безпосередньо оголошеного інтерфейсу, false інакше.
     */
    bool implements(std::string_view name) const;

    /**
     * @brief Перевіряє прапорці abstract та interface.
     *
     * @return true для конкретного класу, false для абстрактного класу або інтерфейсу.
     */
    bool isConcrete() const;

    /**
     * @brief Повертає кількість оголошених полів.
     *
     * @return Кількість статичних і нестатичних полів класу.
     */
    uint16_t fieldCount() const;

    /**
     * @brief Повертає розмір таблиці констант класу.
     *
     * @return Кількість записів constant pool.
     */
    uint16_t poolCount() const
    {
      return _count;
    }

    /**
     * @brief Читає метадані оголошеного поля.
     *
     * @param index Позиція у таблиці полів від нуля.
     * @return Опис поля або порожній запис за межами таблиці.
     */
    FieldInfo fieldAt(uint16_t index) const;

    /**
     * @brief Читає CONSTANT_Integer зі збереженням бітів знака.
     *
     * @param index Індекс константи.
     * @param[out] value Біти цілого Java.
     * @return true для цілого числа, false для іншого типу чи хибного індексу.
     */
    bool readInteger(uint16_t index, uint32_t& value) const;

    /**
     * @brief Читає біти CONSTANT_Float без перетворення.
     *
     * @param index Індекс константи.
     * @param[out] value Біти числа Java float.
     * @return true для числа float, false для іншого типу чи хибного індексу.
     */
    bool readFloat(uint16_t index, uint32_t& value) const;

    /**
     * @brief Зчитує двослотову константу без перетворення її бітів.
     *
     * @param index Індекс у таблиці констант.
     * @param[out] high Старші 32 біти.
     * @param[out] low Молодші 32 біти.
     * @return Дескриптор J або D, нуль для інших типів.
     */
    char readWide(uint16_t index, uint32_t& high, uint32_t& low) const;

    /**
     * @brief Знаходить байти CONSTANT_String у форматі Modified UTF-8.
     *
     * @param index Індекс константи.
     * @return Подання рядка, data() дорівнює nullptr для хибного посилання.
     */
    std::string_view stringLiteral(uint16_t index) const;

  private:
    /**
     * @brief Перевіряє індекс і тип константи.
     *
     * @param index Індекс у constant pool.
     * @param tag Очікуваний тип.
     * @return Адреса даних після типу або nullptr за невідповідності.
     */
    const uint8_t* constant(uint16_t index, uint8_t tag) const;

    /**
     * @brief Читає рядок із constant pool.
     *
     * @param index Індекс рядка.
     * @return Подання байтів modified UTF-8 або порожній рядок.
     */
    std::string_view utf8(uint16_t index) const;

    /**
     * @brief Перевіряє структуру класу та запам'ятовує позицію методів.
     *
     * @param name Очікуване ім'я класу.
     * @return true у разі успіху, false для пошкодженого чи непідтримуваного класу.
     */
    bool parse(const char* name);

    Resource _file;
#if JME_DIAGNOSTICS_ENABLED
    Diagnostics::Allocations* _allocation_stats{nullptr};
#endif
    std::unique_ptr<uint32_t[], ReleaseBuffer> _pool;
    std::unique_ptr<uint32_t[], ReleaseBuffer> _fields;
    uint32_t _methods{0};
    uint32_t _header{0};
    uint16_t _field_count{0};
    uint16_t _count{0};
    uint16_t _self{0};
    uint16_t _parent{0};
  };
}  // namespace pixeler::jme

#endif  // JME_ENABLED
