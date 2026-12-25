#pragma once

#include <vector>

#include "ClassFile.h"
#include "Heap.h"
#include "Diagnostics.h"
#include "config/config.hpp"

namespace pixeler
{
  class SynthGenerator;
  class AmrDecoder;
}  // namespace pixeler

namespace pixeler::jme
{

  struct ResolvedEntry;
  struct MethodInfo;

  class Machine
  {
  public:
    enum class Status : uint8_t
    {
      RUNNING,
      FRAME_READY,
      IDLE,
      FINISHED,
      ERROR
    };

    /**
     * @brief Прив'язує VM до даних відкритої гри.
     *
     * @param jar Архів, що живе довше за VM.
     * @param main_class Стартовий клас із цього архіву.
     * @param heap_bytes Ліміт купи у байтах або нуль для стандартного значення.
     */
    Machine(const JarArchive& jar, const ClassFile& main_class, uint32_t heap_bytes = 0);
    ~Machine();

    /**
     * @brief Готує стек і логічне полотно.
     *
     * @param width Ширина полотна.
     * @param height Висота полотна.
     * @param volume Гучність сеансу у відсотках (0–100).
     * @param frame_delay_ms Пауза потоку після запиту кадру у мс або 0 без обмеження.
     * @param windows_1251 Чи використовувати Windows-1251 як типове кодування рядків.
     * @return true після ініціалізації, false у разі помилки.
     */
    bool start(uint16_t width, uint16_t height, uint8_t volume = 50, uint16_t frame_delay_ms = 0, bool windows_1251 = false);

    /**
     * @brief Продовжує виконання з поточної інструкції.
     *
     * @return Поточний стан VM.
     */
    Status tick();

    /**
     * @brief Перевіряє, чи виконується малювання Canvas.
     *
     * @return true під час paint(), false після його завершення.
     */
    bool isPainting() const;

    /**
     * @brief Фіксує нові натискання до наступного виклику обробника Canvas.
     *
     * @param keys Маска клавіш телефону.
     * @param repeat Маска автоповтору.
     */
    void setKeys(uint16_t keys, uint16_t repeat);

    /**
     * @brief Переводить дотик у координати полотна та ставить подію в чергу.
     *
     * @param down Чи утримується дотик.
     * @param x Координата X дисплея.
     * @param y Координата Y дисплея.
     */
    void setPointer(bool down, uint16_t x, uint16_t y);

    /**
     * @brief Припиняє поточну роботу й планує destroyApp(true) для запущеного MIDlet.
     */
    void requestStop();

  private:
    /**
     * @brief Викликає наступний метод слухача пошуку пристроїв.
     *
     * @return true після планування події, false за помилки VM.
     */
    bool dispatchBluetoothInquiry();

    /**
     * @brief Передає Java-слухачу результат пошуку сервісу.
     *
     * @return true після планування події, false за помилки VM.
     */
    bool dispatchBluetoothService();

    /**
     * @brief Планує послідовний виклик слухача в окремому потоці VM.
     *
     * @return true якщо подію заплановано або попередня ще виконується, false за нестачі ресурсів.
     */
    bool scheduleBluetoothInquiry();

    /**
     * @brief Замінює поточний тон без очікування завершення ноти.
     *
     * @param note Номер MIDI-ноти.
     * @param duration Тривалість у мілісекундах.
     * @param volume Гучність ноти у відсотках.
     * @return true після обробки запиту, false для недопустимої ноти або тривалості.
     */
    bool playTone(int32_t note, int32_t duration, int32_t volume);

    /**
     * @brief Готує спільний синтезатор для тонів і MIDI.
     *
     * @return true за готовності, false при вимкненому або недоступному звуці.
     */
    bool prepareSynth();

    /**
     * @brief Декодує наступні кадри активного AMR-програвача.
     */
    void updateAmr();

    /** @brief Оновлює активний WAV або AMR-програвач. */
    void updateEffect();

    /**
     * @brief Зупиняє звуковий ефект і, за потреби, ставить подію слухачу.
     *
     * @param event Назва події або nullptr без повідомлення.
     */
    void stopEffect(const char* event);

    /** @brief Передає наступну порцію WAV до спільного аудіовиходу. */
    void updateWav();

    /**
     * @brief Перемотує активний WAV-програвач.
     *
     * @param position Бажана позиція в мікросекундах.
     */
    void seekWav(uint32_t position);

    /**
     * @brief Перемотує активний AMR до межі кадру.
     *
     * @param position Бажана позиція в мікросекундах.
     * @return true після перемотування, false за помилки декодування.
     */
    bool seekAmr(uint32_t position);

    /**
     * @brief Обробляє методи класів M3G (JSR 184) поза швидким циклом.
     *
     * @param opcode Код інструкції виклику.
     * @param method Перевірена сигнатура методу.
     * @param values Аргументи виклику разом з одержувачем.
     * @param args Кількість слотів аргументів.
     * @param[out] handled true якщо метод розпізнано й оброблено.
     * @return true за успіху або перехопленого винятку, false за помилки VM.
     */
    bool m3gOp(uint8_t opcode, MemberRef method, const Slot* values, uint16_t args, bool& handled);

    /**
     * @brief Виконує виклик Manager.createPlayer або Player.
     *
     * @param method Перевірена сигнатура.
     * @param count Кількість слотів аргументів включно з одержувачем.
     * @return true після виконання чи перехоплення винятку, false за помилки VM.
     */
    bool mediaOp(MemberRef method, uint16_t count);

    /**
     * @brief Обробляє гучність окремого MMAPI-програвача.
     *
     * @param method Перевірена сигнатура методу.
     * @param count Кількість слотів аргументів разом з одержувачем.
     * @return true після обробки, false для непідтримуваного виклику чи стану.
     */
    bool volumeOp(MemberRef method, uint16_t count);

    /**
     * @brief Відтворює чергову порцію MIDI-подій за годинником VM.
     */
    void updateMidi();

    /**
     * @brief Зупиняє активний програвач та планує повідомлення слухачу.
     *
     * @param event Назва події або nullptr для закриття без повідомлення.
     */
    void stopMidi(const char* event);

    /**
     * @brief Передає подію PlayerListener на основному стеку.
     *
     * @return true після входу до playerUpdate, false за помилки виклику.
     */
    bool dispatchMedia();

    /**
     * @brief Готує шаблон полів і константи завантаженого класу.
     *
     * @param[out] target Клас після зв'язування з батьківським класом.
     * @return true за успіху, false за помилки даних або пам'яті.
     */
    bool initFields(LoadedClass& target);

    /**
     * @brief Завантажує рядок із повторною спробою після GC.
     *
     * @param owner Клас із таблицею констант.
     * @param index Індекс CONSTANT_String.
     * @return Посилання на рядок або порожній слот за помилки.
     */
    Slot loadString(const ClassFile& owner, uint16_t index);

    struct Frame;
    struct Worker;
    struct WaitState
    {
      uint64_t deadline{0};
      Slot object{};
      uint32_t depth{0};
      bool notified{false};
      bool interrupted{false};
    };

    /**
     * @brief Вибирає готовий потік і відновлює його стек.
     *
     * @return true для готової роботи, false під час очікування.
     */
    bool selectWorker();

    /**
     * @brief Міняє місцями стек основного потоку й вибраного виконавця.
     *
     * @param worker Потік або задача таймера.
     */
    void swapStack(Worker& worker);

    /**
     * @brief Перевіряє доступність монітора для виконавця.
     *
     * @param object Очікуваний об'єкт або порожній слот без очікування.
     * @param worker Виконавець або nullptr для основного потоку.
     * @return true якщо виконавець може продовжити, false якщо монітор зайнятий.
     */
    bool monitorAvailable(Slot object, const Worker* worker) const;

    /**
     * @brief Захоплює доступний монітор поточним виконавцем.
     *
     * @param object Об'єкт монітора.
     * @return true після захоплення, false при переповненні лічильника.
     */
    bool acquireMonitor(Slot object);

    /**
     * @brief Звільняє один рівень монітора поточного виконавця.
     *
     * @param object Об'єкт монітора.
     * @return true після звільнення, false якщо виконавець не володіє монітором.
     */
    bool releaseMonitor(Slot object);

    /**
     * @brief Перевіряє готовність потоку після Object.wait.
     *
     * @param wait Стан очікування потоку.
     * @param worker Виконавець або nullptr для основного потоку.
     * @return true якщо очікування завершилось і монітор доступний, false інакше.
     */
    bool waitReady(const WaitState& wait, const Worker* worker) const;

    /**
     * @brief Відновлює монітор поточного потоку після Object.wait.
     *
     * @param[in,out] wait Стан очікування потоку.
     * @return true після відновлення або без очікування, false за помилки.
     */
    bool resumeWait(WaitState& wait);

    /**
     * @brief Обробляє запуск, очікування та скасування Java-потоків і таймерів.
     *
     * @param method Метод Thread, Timer чи TimerTask.
     * @param args Перевірені аргументи зі стека.
     * @param[out] result Результат виклику або порожній слот для void.
     * @return true після обробки, false за помилки виклику чи нестачі ресурсів.
     */
    bool schedule(MemberRef method, const Slot* args, Slot& result);
    enum class PointerAction : uint8_t
    {
      PRESS,
      DRAG,
      RELEASE
    };

    struct PointerEvent
    {
      uint16_t x;
      uint16_t y;
      PointerAction action;
    };

    enum class Stage : uint8_t
    {
      INIT_CLASS,
      CONSTRUCT,
      START,
      PAINT,
      STOP
    };

    /**
     * @brief Заплановує наступний виклик життєвого циклу.
     *
     * @return true за успіху, false за відсутності необхідного методу.
     */
    bool advance();

    /**
     * @brief Починає відкладене малювання, зберігаючи кадр serviceRepaints.
     *
     * @return true після обробки запиту, false за помилки входу до paint.
     */
    bool paint();

    /**
     * @brief Передає одну подію вводу між викликами Java.
     *
     * @return true після обробки або за відсутності методу, false для хибного методу.
     */
    bool dispatchKey();

    /**
     * @brief Вибирає команду з найменшим номером пріоритету для програмної клавіші.
     *
     * @param list Масив команд поточного полотна.
     * @param right Права програмна клавіша.
     * @return Команда або порожній слот за відсутності прив'язки.
     */
    Slot selectCommand(Slot list, bool right);

    /**
     * @brief Обчислює висоту полотна без рядка програмних клавіш.
     *
     * @param canvas Об'єкт Canvas.
     * @return Доступна грі висота в пікселях.
     */
    uint16_t canvasHeight(Slot canvas);

    /**
     * @brief Підписує програмні клавіші після малювання кадру.
     *
     * @return true за успіху або без панелі, false за помилки тексту.
     */
    bool drawCommands();

    /**
     * @brief Передає наступну подію дотику активному Canvas.
     *
     * @return true за успіху або відсутності обробника, false за помилки виклику.
     */
    bool dispatchPointer();

    /**
     * @brief Створює кадр на спільному стеку слотів.
     *
     * @param owner Клас методу.
     * @param name Ім'я методу.
     * @param code Опис байткоду.
     * @param args Кількість слотів аргументів на вершині стека.
     * @param result Дескриптор результату методу.
     * @return true після створення кадру, false для хибного коду чи переповнення.
     */
    bool enter(const ClassFile& owner, std::string_view name, MethodCode code, uint16_t args, std::string_view result = "V");

    /**
     * @brief Виконує одну інструкцію.
     *
     * @param[in,out] frame Активний кадр.
     * @return true за успіху, false для некоректної або непідтримуваної операції.
     */
    bool step(Frame& frame);

    /**
     * @brief Передає виняток найближчому відповідному обробнику Java.
     *
     * @param exception Об'єкт Throwable або null для athrow.
     * @return true при переході в обробник, false для неперехопленого винятку чи хибного коду.
     */
    bool throwObject(Slot exception);

    /**
     * @brief Створює виняток нативної операції.
     *
     * @param name Внутрішнє ім'я класу винятку.
     * @return true для перехопленого винятку, false за помилки.
     */
    bool raiseException(std::string_view name);

    /**
     * @brief Викликає метод застосунку або вбудовану реалізацію MIDP.
     *
     * @param[in,out] frame Кадр виклику.
     * @param opcode Тип виклику JVM.
     * @param method Символьне посилання на метод.
     * @param resolved_owner Вже завантажений клас-власник або nullptr.
     * @return true після обробки виклику, false для хибної сигнатури чи аргументів.
     */
    bool invoke(Frame& frame, uint8_t opcode, MemberRef method, const LoadedClass* resolved_owner = nullptr);

    /**
     * @brief Виконує операцію Vector над перевіреними аргументами.
     *
     * @param method Сигнатура методу.
     * @param args Одержувач і параметри на стеку.
     * @param[out] result Результат методу або порожній слот для void.
     * @param[out] exception Ім'я винятку Java, якщо операцію не вдалося виконати.
     * @return true після виконання, false для хибного індексу, методу чи нестачі пам'яті.
     */
    bool vectorOp(MemberRef method, const Slot* args, Slot& result, std::string_view& exception);

    /**
     * @brief Змінює місткість масиву посилань зі збереженням даних.
     *
     * @param[in,out] buffer Масив у полі об'єкта.
     * @param size Кількість слотів для копіювання.
     * @param capacity Нова місткість.
     * @return true після заміни, false при помилці виділення чи копіювання.
     */
    bool resizeReferences(Slot& buffer, uint32_t size, uint32_t capacity);

    enum class TextEncoding : uint8_t
    {
      UTF8,
      LATIN1,
      ASCII,
      WINDOWS_1251,
      UNSUPPORTED
    };

    /**
     * @brief Визначає підтримуване ім'я кодування без урахування регістру ASCII.
     *
     * @param name Ім'я кодування.
     * @return Відповідне кодування або UNSUPPORTED.
     */
    static TextEncoding textEncoding(std::u16string_view name);

    /**
     * @brief Виконує метод String або StringBuffer.
     *
     * @param method Сигнатура методу.
     * @param args Одержувач і перевірені аргументи.
     * @param[out] result Значення методу або порожній слот для void.
     * @return true після виконання, false за помилки.
     */
    bool stringOp(MemberRef method, const Slot* args, Slot& result);

    /**
     * @brief Виділяє рядок або масив з однією повторною спробою після GC.
     *
     * @param length Кількість елементів.
     * @param type Код newarray, нуль для рядка.
     * @return Посилання або порожній слот за помилки.
     */
    Slot allocate(uint32_t length, uint8_t type = 0);

    /**
     * @brief Декодує байти в незалежний Java-рядок.
     *
     * @param text Вхідні байти.
     * @param modified Чи використано формат DataInputStream.readUTF.
     * @return Рядок або порожній слот за помилки.
     */
    Slot decode(std::string_view text, bool modified = false);

    /**
     * @brief Завантажує PNG за іменем ресурсу в JAR.
     *
     * @param[in,out] value Рядок із шляхом, який замінюється посиланням Image.
     * @return true після завантаження або перехоплення IOException, false за іншої помилки.
     */
    bool loadImage(Slot& value);

    /**
     * @brief Декодує PNG з наявного буфера в незмінне зображення.
     *
     * @param data Байти PNG.
     * @param size Кількість байтів.
     * @param[out] image Посилання Image або порожній слот за помилки формату.
     * @return true після декодування чи помилки формату, false за нестачі пам'яті.
     */
    bool decodeImage(uint8_t* data, uint32_t size, Slot& image);

    /**
     * @brief Виділяє буфер зображення з повторною спробою після GC.
     *
     * @param width Ширина в пікселях.
     * @param height Висота в пікселях.
     * @param writable Дозволити малювання через Graphics.
     * @param opaque Чи всі пікселі непрозорі.
     * @return Посилання Image або порожній слот за нестачі пам'яті.
     */
    Slot createImage(uint16_t width, uint16_t height, bool writable, bool opaque = false);

    /**
     * @brief Обробляє операції потоків читання й запису над масивом байтів.
     *
     * @param method Метод Java IO.
     * @param args Перевірені аргументи включно з одержувачем.
     * @param[out] result Один або два слоти результату, для void залишаються порожніми.
     * @param[out] exception Клас винятку Java для помилки потоку.
     * @return true після обробки, false за помилки аргументів або читання.
     */
    bool streamOp(MemberRef method, const Slot* args, Slot* result, std::string_view& exception);

    /**
     * @brief Запускає потокову операцію поверх Java-підкласу InputStream або OutputStream.
     *
     * @param[in,out] frame Поточний кадр виклику.
     * @param method Сигнатура методу потоку.
     * @param stream_target Розгорнутий базовий потік.
     * @param count Кількість слотів аргументів включно з одержувачем.
     * @param[out] exception Клас винятку Java у разі помилки аргументів чи стану.
     * @return true після запуску або виконання делегації, false за помилки.
     */
    bool startJavaStream(Frame& frame, MemberRef method, Slot stream_target, uint16_t count, std::string_view& exception);

    /**
     * @brief Продовжує покрокове читання або запис поверх Java-потоку в межах кадру.
     *
     * @param[in,out] frame Активний кадр із незавершеною потоковою операцією.
     * @return true після кроку або завершення операції, false за помилки VM.
     */
    bool streamStep(Frame& frame);

    /**
     * @brief Обробляє успадковані або базові методи java.lang.Object.
     *
     * @param opcode Код виклику JVM.
     * @param method Сигнатура методу.
     * @param args Кількість слотів аргументів включно з одержувачем.
     * @return true після виконання чи передачі керування Java-методу, false за помилки.
     */
    bool dispatchObject(uint8_t opcode, MemberRef method, uint16_t args);

    /**
     * @brief Повертає базовий нативний клас для завантаженого класу Java.
     *
     * @param type Клас об'єкта або цільовий клас виклику.
     * @return Запис нативного предка або nullptr, якщо предок не нативний.
     */
    const LoadedClass* nativeBase(const LoadedClass* type) const;

    /**
     * @brief Шукає Java-метод у класі та його предках із кешуванням результату.
     *
     * @param type Клас одержувача або клас виклику.
     * @param name Ім'я методу з даних класу або статичного рядка.
     * @param signature Дескриптор методу з даних класу або статичного рядка.
     * @param[out] code Знайдений код або порожній опис.
     * @return Клас, що оголосив метод, або nullptr, якщо метод не знайдено.
     */
    const ClassFile* lookup(const LoadedClass* type, std::string_view name, std::string_view signature, MethodCode& code);

    /**
     * @brief Завантажує й перевіряє збереження поточного набору MIDlet.
     *
     * @return true для коректного або нового сховища, false за помилки.
     */
    bool loadStores();

    /**
     * @brief Записує нову версію RMS через тимчасовий файл.
     *
     * @param[in,out] next Нові дані, переходять у власність VM після заміни файла.
     * @return true після збереження, false якщо заміна не відбулася.
     */
    bool saveStores(Resource& next);

    /**
     * @brief Перемикає активний набір RMS.
     *
     * @param index Індекс завантаженого набору.
     */
    void selectStores(uint32_t index);

    /**
     * @brief Завантажує RMS іншого набору MIDlet.
     *
     * @param vendor Назва постачальника.
     * @param suite Назва набору.
     * @param[out] index Індекс завантаженого набору.
     * @param[out] missing Чи відсутній файл набору.
     * @return true після завантаження або виявлення відсутнього файла, false за помилки.
     */
    bool loadForeignStores(Slot vendor, Slot suite, uint32_t& index, bool& missing);

    /**
     * @brief Виконує виклик RecordStore та оновлює стек Java.
     *
     * @param method Метод RMS.
     * @param count Кількість перевірених слотів аргументів з одержувачем.
     * @return true після виконання або перехоплення винятку, false за помилки VM.
     */
    bool recordStoreOp(MemberRef method, uint16_t count);

    /**
     * @brief Перебудовує індекс записів RMS без фільтра й компаратора.
     *
     * @param enumeration Об'єкт перебору, доступний збирачу сміття.
     * @param pos Позиція сховища у завантаженому файлі.
     * @param preserve Чи зберегти поточну позицію, якщо можливо.
     * @return true після побудови індексу, false за нестачі пам'яті чи хибного стану.
     */
    bool rebuildRecordEnumeration(Slot enumeration, uint32_t pos, bool preserve);

    /**
     * @brief Виконує операцію перебору записів RMS.
     *
     * @param method Метод перебору.
     * @param count Кількість слотів аргументів з одержувачем.
     * @return true після виконання чи перехоплення винятку, false за помилки VM.
     */
    bool recordEnumerationOp(MemberRef method, uint16_t count);

    enum class GraphicsOp : uint8_t
    {
      NONE,
      GET_COLOR,
      GET_STROKE_STYLE,
      GET_RED,
      GET_GREEN,
      GET_BLUE,
      GET_TRANSLATE_X,
      GET_TRANSLATE_Y,
      GET_CLIP_X,
      GET_CLIP_Y,
      GET_CLIP_W,
      GET_CLIP_H,
      SET_COLOR_1,
      SET_STROKE_STYLE,
      TRANSLATE,
      SET_COLOR_3,
      DRAW_IMAGE,
      DRAW_REGION,
      DRAW_RGB,
      DRAW_ARC,
      FILL_ARC,
      FILL_TRIANGLE,
      FILL_RECT,
      DRAW_RECT,
      DRAW_LINE,
      CLIP_RECT,
      SET_CLIP
    };

    /**
     * @brief Перетворює ім'я та сигнатуру методу Graphics у числовий код операції.
     *
     * @param method Символьне посилання на метод Graphics.
     * @return Код операції або GraphicsOp::NONE для непідтримуваного методу.
     */
    static GraphicsOp classifyGraphicsOp(MemberRef method);

    /**
     * @brief Виконує підтримувану операцію Graphics за числовим кодом без порівняння рядків.
     *
     * @param op Код операції Graphics.
     * @param available Кількість операндів кадру.
     * @return true за успіху, false для хибного виклику або невідомого методу.
     */
    bool drawOp(GraphicsOp op, uint16_t available);

    /**
     * @brief Виконує метод Graphics на дисплеї або у буфері GameCanvas.
     *
     * @param method Посилання на метод.
     * @param available Кількість операндів кадру.
     * @return true за успіху, false для хибного виклику або невідомого методу.
     */
    bool draw(MemberRef method, uint16_t available);

    /**
     * @brief Виконує підтримувані операції Nokia DirectGraphics.
     *
     * @param method Посилання на метод.
     * @param count Кількість аргументів разом з одержувачем.
     * @return true після виконання чи перехоплення винятку, false за помилки VM.
     */
    bool directGraphicsOp(MemberRef method, uint16_t count);

    /**
     * @brief Вимірює або малює текст шрифтом LCDUI.
     *
     * @param method Метод Font чи Graphics.
     * @param args Перевірені аргументи з одержувачем.
     * @param[out] result Значення методу або порожній слот для void.
     * @return true після виконання, false для некоректного виклику.
     */
    bool fontOp(MemberRef method, const Slot* args, Slot& result);

    /**
     * @brief Обмежує запитану область фізичними межами логічного полотна.
     *
     * @param region Чотири аргументи x, y, w, h або nullptr для всього полотна.
     * @return Перетин із полотном із невключними правою і нижньою межами.
     */
    ClipRect canvasRegion(const Slot* region);

    /**
     * @brief Передає прямокутник GameCanvas на дисплей Pixeler.
     *
     * @param canvas Екземпляр GameCanvas.
     * @param region Область у межах полотна.
     * @return true за успіху, false для некоректного буфера.
     */
    bool flushCanvas(Slot canvas, ClipRect region);

    /**
     * @brief Перевіряє, чи можна присвоїти значення типу Java.
     *
     * @param value Слот зі стека.
     * @param type Дескриптор поля, аргументу чи результату.
     * @return true для сумісного значення, false для несумісного.
     */
    bool accepts(Slot value, std::string_view type) const;

    /**
     * @brief Завантажує клас із ланцюжком предків без виконання Java-коду.
     *
     * @param name Внутрішнє ім'я класу.
     * @return Запис класу або nullptr за помилки зв'язування.
     */
    LoadedClass* resolve(std::string_view name);

    enum class InitResult : uint8_t
    {
      READY,
      PENDING,
      THROWN,
      ERROR
    };

    /**
     * @brief Планує найближчий потрібний статичний ініціалізатор, починаючи з предків.
     *
     * @param type Клас, який буде використано.
     * @return Стан ініціалізації або обробки винятку.
     */
    InitResult initialize(LoadedClass& type);

    /**
     * @brief Виділяє стек VM у внутрішній RAM або PSRAM.
     *
     * @return Адреса стека або nullptr, якщо виділення не вдалося.
     */
    Slot* allocateStack();

    /**
     * @brief Позначає ініціалізатори у видалених кадрах як невдалі.
     *
     * @param remaining_depth Кількість кадрів, які залишаться після розкручування стека.
     */
    void failInitializers(uint16_t remaining_depth);

    /**
     * @brief Виділяє поля окремого екземпляра, включно з успадкованими.
     *
     * @param type Фактичний клас об'єкта.
     * @return Посилання або порожній слот у разі помилки.
     */
    Slot createObject(const LoadedClass& type);

    /**
     * @brief Перевіряє сумісність ненульового посилання з іменованим типом.
     *
     * @param value Значення зі стека.
     * @param name Внутрішнє ім'я класу або інтерфейсу.
     * @return true для екземпляра відповідного типу, false інакше.
     */
    bool instanceOf(Slot value, std::string_view name) const;

    /**
     * @brief Читає чи записує статичне або нестатичне поле.
     *
     * @param frame Кадр поточної інструкції.
     * @param opcode Тип операції з полем.
     * @param field Посилання на поле.
     * @param index Індекс посилання в таблиці констант класу виклику.
     * @return true за успіху, false за помилки доступу або типу.
     */
    bool accessField(const Frame& frame, uint8_t opcode, MemberRef field, uint16_t index);

    /**
     * @brief Виконує інструкцію масиву з повторною спробою після збирання сміття.
     *
     * @param available Кількість операндів поточного кадру.
     * @param opcode Інструкція JVM.
     * @param type Тип елемента для newarray.
     * @return true за успіху, false для хибного доступу чи нестачі пам'яті.
     */
    bool arrayOp(uint16_t available, uint8_t opcode, uint8_t type);

    /**
     * @brief Збирає недоступні об'єкти й масиви.
     */
    void collect();

    struct FieldCache
    {
      const ClassFile* owner{nullptr};
      LoadedClass* type{nullptr};
      const LoadedClass* receiver{nullptr};
      uint32_t offset{0};
      uint16_t index{0};
      uint16_t access{0};
      uint8_t width{0};
      bool static_ready{false};
    };

    struct MethodCache
    {
      const LoadedClass* type{nullptr};
      const ClassFile* owner{nullptr};
      std::string_view name;
      std::string_view signature;
      MethodCode code;
    };

    struct MemberCache
    {
      const ClassFile* owner{nullptr};
      LoadedClass* resolved{nullptr};
      MemberRef member{};
      uint16_t index{0};
      uint8_t opcode{0};
    };

    struct BoundaryEntry
    {
      const uint8_t* code{nullptr};
      std::unique_ptr<uint8_t[], ReleaseBuffer> map;
    };

    struct SignatureCache
    {
      std::string_view signature;
      std::string_view result;
      uint16_t arguments{0};
    };

    struct ConstantCache
    {
      const ClassFile* owner{nullptr};
      uint32_t value{0};
      uint16_t index{0};
    };

    /**
     * @brief Повертає або створює таблицю розв'язаних констант класу.
     *
     * @param owner Клас-власник таблиці констант.
     * @return Масив записів або nullptr за нестачі пам'яті.
     */
    ResolvedEntry* resolvedPool(const ClassFile* owner);

    /**
     * @brief Повертає кешований опис Java-методу для швидкого входу.
     *
     * @param owner Клас, що оголошує метод.
     * @param name Ім'я методу.
     * @param code Метадані байткоду.
     * @param args Кількість слотів аргументів.
     * @param result Дескриптор типу результату.
     * @return Опис методу або nullptr за помилки перевірки меж чи пам'яті.
     */
    const MethodInfo* getMethodInfo(const ClassFile& owner, std::string_view name, MethodCode code, uint16_t args, std::string_view result);

    /**
     * @brief Швидко створює кадр для несинхронізованого Java-методу.
     *
     * @param method Підготовлений опис методу.
     * @return true після входу, false при переповненні стека.
     */
    bool enterFast(const MethodInfo& method);

    /**
     * @brief Замінює опкод у байткоді на швидкий варіант зі збереженням оригіналу для відновлення.
     *
     * @param site Адреса опкоду в байткоді методу.
     * @param quick_op Новий швидкий опкод.
     */
    void quickenOpcode(const uint8_t* site, uint8_t quick_op);

    /**
     * @brief Виконує порцію байткоду у швидкому циклі з регістровим станом.
     *
     * @param started Час початку порції в мс.
     */
    void runSlice(unsigned long started);

    struct QuickSite
    {
      uint8_t* ptr;
      uint8_t original;
    };

    FieldCache _field_cache[128]{};
    MethodCache _method_cache[128]{};
    MemberCache _member_cache[128]{};
    SignatureCache _signature_cache[64]{};
    ConstantCache _constant_cache[64]{};
    uint16_t _boundary_cache[256]{};
    uint16_t _method_info_cache[256]{};
    LoadedClass* _class_hash[256]{};
    std::vector<BoundaryEntry> _boundary_entries;
    std::vector<std::unique_ptr<MethodInfo>> _methods;
    std::vector<QuickSite> _quickened_sites;
    const JarArchive& _jar;
    const ClassFile& _main;
    std::vector<std::unique_ptr<LoadedClass>> _classes;
    LoadedClass* _entry{nullptr};
    std::unique_ptr<Frame[]> _frames;
    std::unique_ptr<Slot[], ReleaseBuffer> _slots;
    std::vector<std::unique_ptr<Worker>> _workers;
    struct Monitor
    {
      Worker* owner;
      Slot object;
      uint32_t depth;
    };
    std::vector<Monitor> _monitors;
    Worker* _active{nullptr};
    Worker* _paint_owner{nullptr};
    WaitState _main_wait{};
    bool _main_interrupted{false};
    bool _main_sleeping{false};
    bool _main_interrupt_exception{false};
    Slot _blocked{};
    Slot _main_thread{};
    uint64_t _now{0};
    uint64_t _wake{0};
    uint64_t _pace_until{0};
    uint8_t _next_worker{0};
    bool _yielded{false};
    Heap _heap;
    struct RmsSuite
    {
      Resource stores;
      uint32_t start{0};
      char path[40]{};
      bool saved{false};
    };
    Resource _stores;
    std::vector<std::unique_ptr<RmsSuite>> _rms_suites;
    std::vector<Slot> _open_stores;
    uint32_t _stores_start{0};
    uint32_t _rms_active{0};
    char _stores_path[40]{};
    bool _stores_saved{false};
    struct MediaEvent
    {
      Slot player;
      Slot listener;
      const char* name;
    };
    std::vector<MediaEvent> _media_events;
    struct SerialCall
    {
      Slot runnable;
      bool repaint_pending{false};
    };
    std::vector<SerialCall> _serial_calls;
    Slot _bluetooth_listener{};
    Slot _bluetooth_local{};
    Slot _bluetooth_service_listener{};
    uint32_t _bluetooth_service_id{0};
    uint8_t _bluetooth_inquiry_result{0};
    uint8_t _bluetooth_service_phase{0};
    uint8_t _bluetooth_service_result{0};
    bool _bluetooth_inquiry_ready{false};
    bool _serial_dispatched{false};
    Slot _player{};
    Slot _effect_player{};
    std::unique_ptr<AmrDecoder> _amr_decoder;
    uint64_t _effect_start{0};
    uint32_t _amr_offset{0};
    uint32_t _amr_frames{0};
    uint32_t _effect_loops{0};
    uint32_t _wav_frame{0};
    uint32_t _wav_phase{0};
    uint32_t _wav_emitted{0};
    uint32_t _wav_base_us{0};
    uint64_t _midi_start{0};
    uint32_t _midi_index{0};
    uint32_t _midi_loops{0};
    struct MidiVoice
    {
      uint8_t channel{0};
      uint8_t note{0};
      uint8_t velocity{0};
      bool active{false};
    };
    MidiVoice _midi_voices[8]{};
    uint8_t _midi_volume[16]{};
    uint8_t _midi_expression[16]{};
    uint8_t _midi_program[16]{};
    uint8_t _midi_next_voice{0};
    std::unique_ptr<SynthGenerator> _synth;
    unsigned long _tone_start{0};
    uint32_t _tone_duration{0};
    Slot _app{};
    Slot _current{};
    struct M3gLight
    {
      Slot light{};
      Slot transform{};
    };
    Slot _graphics3d{};
    std::vector<M3gLight> _m3g_lights;
    Slot _runtime{};
    GraphicsState _screen{};
    ClipRect _dirty{};
    ClipRect _paint_clip{};
    uint16_t _paint_depth{0};
    uint16_t _frame_delay_ms{0};
    uint16_t _width{0};
    uint16_t _height{0};
    uint16_t _top{0};
    uint16_t _depth{0};
    uint16_t _held{0};
    uint16_t _pressed{0};
    uint16_t _delivered{0};
    uint16_t _command_keys{0};
    uint16_t _repeat{0};
    uint16_t _latched{0};
    PointerEvent _events[6]{};
    uint16_t _touch_x{0};
    uint16_t _touch_y{0};
    uint8_t _event_count{0};
    uint8_t _volume{0};
    uint8_t _paint_ticks{0};
    uint8_t _worker_credit{0};
    bool _touch_down{false};
    bool _captured{false};
    Stage _stage{Stage::INIT_CLASS};
    Status _status{Status::ERROR};
    bool _initial_repaint{false};
    bool _outside_screen_drawn{false};
    bool _windows_1251{false};
    bool _encoding_warning{false};
#if JME_DIAGNOSTICS_ENABLED
    Diagnostics::Vm _diagnostics;
#endif
  };
}  // namespace pixeler::jme
