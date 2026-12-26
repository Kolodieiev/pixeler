#pragma once

#include <cstdint>
#include <vector>

#include "../Diagnostics3D.h"
#include "../math/Vec3.h"
#include "Mesh3D.h"

namespace pixeler
{
#pragma pack(push, 1)
  /**
   * @brief Бінарний заголовок файлу вершинної анімації .p3a (Pixeler 3D Animation).
   */
  struct P3AHeader
  {
    char magic[4];          // "P3A1"
    uint16_t vertex_count;  // Кількість вершин у кожному кадрі
    uint16_t index_count;   // Кількість індексів трикутників
    uint16_t frame_count;   // Загальна кількість ключових кадрів у файлі
    uint16_t clip_count;    // Кількість анімаційних кліпів (Idle, Walk, Run...)
  };

  /**
   * @brief Опис одного анімаційного кліпу всередині .p3a.
   */
  struct P3AClipDesc
  {
    char name[16];          // Назва кліпу (ASCII, null-terminated)
    uint16_t start_frame;   // Індекс першого кадру кліпу
    uint16_t frame_count;   // Кількість кадрів у кліпі (>= 1)
    float fps;              // Базова швидкість відтворення (кадрів/сек)
  };

  /**
   * @brief Позиція та нормаль однієї вершини у ключовому кадрі анімації.
   */
  struct P3AFrameVert
  {
    Vec3 pos;
    Vec3 normal;
  };
#pragma pack(pop)

  /**
   * @brief Анімований 3D-меш із ключовими кадрами вершин (Vertex Keyframe Animation, формат .p3a).
   * Забезпечує плавну інтерполяцію між кадрами та плавний перехід (crossfade) між кліпами без витрат на скелетні матриці на MCU.
   */
  class AnimatedMesh3D
  {
  public:
    AnimatedMesh3D() = default;
    ~AnimatedMesh3D();

    AnimatedMesh3D(const AnimatedMesh3D&) = delete;
    AnimatedMesh3D& operator=(const AnimatedMesh3D&) = delete;

    AnimatedMesh3D(AnimatedMesh3D&& other) noexcept;
    AnimatedMesh3D& operator=(AnimatedMesh3D&& other) noexcept;

    /**
     * @brief Завантажує анімований меш із бінарного файлу .p3a (експортованого з Blender).
     *
     * @param p3a_path Шлях до файлу .p3a.
     * @return true - Якщо файл успішно завантажено. false - Інакше.
     */
    bool load(const char* p3a_path);

    /**
     * @brief Виділяє пам'ять для процедурної або програмно зібраної ключової анімації.
     *
     * @param vertex_count Кількість вершин.
     * @param index_count Кількість індексів трикутників.
     * @param frame_count Загальна кількість ключових кадрів.
     * @return true - Якщо пам'ять успішно виділено. false - Інакше.
     */
    bool allocate(uint16_t vertex_count, uint16_t index_count, uint16_t frame_count);

    /**
     * @brief Реєструє анімаційний кліп у межах виділених ключових кадрів.
     *
     * @param name Назва кліпу (до 15 символів).
     * @param start_frame Початковий кадр кліпу.
     * @param frame_count Кількість кадрів кліпу.
     * @param fps Швидкість відтворення (кадрів/сек).
     * @return uint16_t Індекс доданого кліпу.
     */
    uint16_t addClip(const char* name, uint16_t start_frame, uint16_t frame_count, float fps);

    /**
     * @brief Повертає змінюваний вказівник на масив вершин вказаного ключового кадру (для програмної генерації).
     *
     * @param frame_idx Індекс кадру (0..frame_count-1).
     * @return P3AFrameVert* Вказівник на початок кадру або nullptr.
     */
    P3AFrameVert* getMutableFrame(uint16_t frame_idx);

    /**
     * @brief Повертає змінюваний вказівник на робочий меш (для заповнення UV та індексів при програмному створенні).
     *
     * @return Mesh3D& Посилання на внутрішній меш.
     */
    Mesh3D& getMutableMesh();

    /**
     * @brief Завершує ініціалізацію після заповнення кадрів: обчислює загальний AABB по всіх кадрах та застосовує кадр 0.
     */
    void finalize();

    /**
     * @brief Запускає відтворення кліпу за індексом.
     *
     * @param clip_idx Індекс кліпу.
     * @param loop true — зациклювати анімацію, false — зупинити на останньому кадрі.
     * @param blend_time Тривалість плавного переходу (crossfade) від попередньої пози в секундах.
     */
    void play(uint16_t clip_idx, bool loop = true, float blend_time = 0.15f);

    /**
     * @brief Запускає відтворення кліпу за його назвою (як у Blender, напр. "Walk", "Idle").
     *
     * @param clip_name Назва кліпу.
     * @param loop true — зациклювати, false — програти один раз.
     * @param blend_time Тривалість плавного переходу в секундах.
     * @return true - Якщо кліп знайдено й запущено. false - Інакше.
     */
    bool playByName(const char* clip_name, bool loop = true, float blend_time = 0.15f);

    /**
     * @brief Задає множник швидкості анімації (1.0f = нормальна швидкість).
     *
     * @param speed_scale Множник швидкості (>= 0).
     */
    void setSpeed(float speed_scale);

    /**
     * @brief Оновлює поточну позу мешу (інтерполює вершини між ключовими кадрами).
     *
     * @param dt Час кадру в секундах.
     * @param diag Опціональний вказівник на Diagnostics3D для профілювання часу анімації.
     */
#if ENGINE3D_DIAGNOSTICS_ENABLED
    void update(float dt, Diagnostics3D* diag = nullptr);
#else
    void update(float dt);
#endif

    /**
     * @brief Звільняє всю пам'ять анімації.
     */
    void clear();

    /**
     * @brief Повертає поточний інтерпольований Mesh3D для передачі в Renderer3D.
     *
     * @return const Mesh3D& Готовий меш поточного кадру.
     */
    const Mesh3D& getMesh() const;

    /**
     * @brief Повертає кількість зареєстрованих кліпів.
     *
     * @return uint16_t Кількість кліпів.
     */
    uint16_t getClipCount() const;

    /**
     * @brief Повертає індекс активного кліпу.
     *
     * @return uint16_t Індекс поточного кліпу.
     */
    uint16_t getCurrentClip() const;

    /**
     * @brief Перевіряє, чи завершився незациклений кліп.
     *
     * @return true - Якщо відтворення дійшло до кінця. false - Інакше.
     */
    bool isFinished() const;

    /**
     * @brief Перевіряє, чи містить об'єкт валідні кадри анімації.
     *
     * @return true - Якщо анімація готова до відтворення. false - Інакше.
     */
    bool isValid() const;

  private:
    void applyPose(uint16_t frame_a, uint16_t frame_b, float alpha, float blend_factor);

  private:
    Mesh3D _mesh{};
    std::vector<P3AClipDesc> _clips;
    P3AFrameVert* _frames{nullptr};
    P3AFrameVert* _blend_from{nullptr};
    float _clip_time{0.0f};
    float _speed_scale{1.0f};
    float _blend_duration{0.0f};
    float _blend_elapsed{0.0f};
    uint16_t _vert_count{0};
    uint16_t _frame_count{0};
    uint16_t _cur_clip{0};
    bool _loop{true};
    bool _finished{false};
  };
}  // namespace pixeler
