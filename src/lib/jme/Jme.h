#pragma once

#include "config/config.hpp"

#if JME_ENABLED

#include "Machine.h"
#include "defines.h"

namespace pixeler
{
  class Jme
  {
  public:
    Jme() = default;
    Jme(const Jme&) = delete;
    Jme& operator=(const Jme&) = delete;

    /**
     * @brief Завантажує перший MIDlet із JAR без виконання байткоду.
     *
     * @param path Шлях до JAR у файловій системі Pixeler.
     * @return true після завантаження стартового класу, false у разі помилки.
     */
    bool init(const char* path);

    /**
     * @brief Готує виконання завантаженого MIDlet із заданим логічним екраном.
     *
     * @param width Ширина полотна в пікселях.
     * @param height Висота полотна в пікселях.
     * @param heap_bytes Ліміт купи у байтах або нуль для стандартного значення.
     * @param volume Гучність сеансу у відсотках (0–100).
     * @param frame_delay_ms Пауза потоку після запиту кадру у мс або 0 без обмеження.
     * @param windows_1251 Чи використовувати Windows-1251 як типове кодування рядків.
     * @return true після підготовки VM, false для непідтримуваного класу чи розміру.
     */
    bool start(uint16_t width, uint16_t height, uint32_t heap_bytes = 0, uint8_t volume = 50, uint16_t frame_delay_ms = 0, bool windows_1251 = false);

    /**
     * @brief Виконує обмежену порцію інструкцій у задачі інтерфейсу.
     *
     * @return Стан виконання або ERROR, якщо VM не запущена.
     */
    jme::Machine::Status tick();

    /**
     * @brief Перевіряє, чи виконується малювання Canvas.
     *
     * @return true під час paint(), false після його завершення або без VM.
     */
    bool isPainting() const;

    /**
     * @brief Передає знімок вводу активному Canvas.
     *
     * @param keys Біти 0–9 для цифр, 10–13 для *, #, лівої та правої soft key.
     * @param repeat Підмножина утримуваних клавіш для повтору.
     */
    void setKeys(uint16_t keys, uint16_t repeat);

    /**
     * @brief Передає знімок дотику активному Canvas.
     *
     * @param down Чи утримується дотик.
     * @param x Координата X дисплея.
     * @param y Координата Y дисплея.
     */
    void setPointer(bool down, uint16_t x, uint16_t y);

    /**
     * @brief Запитує завершення MIDlet. Наступні tick() виконують destroyApp.
     */
    void requestStop();

    /**
     * @brief Повертає назву гри з маніфесту.
     *
     * @return Назва MIDlet або порожній рядок, якщо гру не завантажено.
     */
    const String& getName() const;

    /**
     * @brief Надає доступ до стартового класу для пошуку методів.
     *
     * @return Посилання на клас до наступної ініціалізації.
     */
    const jme::ClassFile& getMainClass() const;

  private:
    jme::JarArchive _jar;
    jme::ClassFile _main_class;
    String _name;
    std::unique_ptr<jme::Machine> _machine;
  };
}  // namespace pixeler

#endif  // JME_ENABLED
