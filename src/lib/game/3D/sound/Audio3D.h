#pragma once

#include <cstdint>

#include "../../sound/SFX.h"
#include "../../sound/SfxPlayer.h"
#include "../config.hpp"
#include "../math/Vec3.h"
#include "../render/Camera3D.h"

namespace pixeler
{
  /**
   * @brief Просторове 3D-джерело звуку (аналог PointLight3D для аудіо).
   * Автоматично змінює гучність за відстанню до камери та стереопанораму (ліво/право).
   */
  struct SoundSource3D
  {
    Vec3 position{};          // Позиція джерела звуку у світових координатах
    float min_dist{2.0f};     // Відстань, ближче якої звук грає на повній гучності max_volume
    float max_dist{24.0f};    // Максимальна дальність чутності (далі гучність = 0)
    uint16_t track_id{0};     // Ідентифікатор активної доріжки у SfxPlayer
    uint8_t max_volume{80};   // Максимальна гучність джерела [0..100]
    bool enabled{false};      // Чи активний слот
    bool enable_pan{true};    // Чи вмикати стереопанораму (ліво/право відносно камери)
  };

  /**
   * @brief Менеджер просторового 3D-звуку сцени.
   * Керує до MAX_SOUND_SOURCES (8) джерелами звуку поверх існуючого мікшера SfxPlayer.
   */
  class Audio3D
  {
  public:
    explicit Audio3D(SfxPlayer& sfx_player);
    ~Audio3D();

    Audio3D(const Audio3D&) = delete;
    Audio3D& operator=(const Audio3D&) = delete;

    /**
     * @brief Додає просторове 3D-джерело звуку в перший вільний слот.
     * SfxPlayer забирає володіння переданим вказівником SFX* (як у addSFX).
     *
     * @param sfx Створений об'єкт SFX* (не nullptr).
     * @param pos Позиція джерела у світових координатах.
     * @param max_dist Максимальна дальність чутності (> min_dist).
     * @param min_dist Радіус повної гучності.
     * @param max_volume Базова гучність [0..100].
     * @param loop true — зациклювати звук (вода, вогнище, двигун), false — одноразовий звук.
     * @param enable_pan true — увімкнути стереопанораму відносно камери.
     * @return int8_t Індекс слота (0..MAX_SOUND_SOURCES-1) або -1, якщо всі слоти зайняті.
     */
    int8_t addSource(SFX* sfx,
                     const Vec3& pos,
                     float max_dist = 24.0f,
                     float min_dist = 2.0f,
                     uint8_t max_volume = 80,
                     bool loop = true,
                     bool enable_pan = true);

    /**
     * @brief Програє одноразовий 3D-звук у заданій точці (клонує шаблонний SFX).
     * Слот автоматично звільняється після завершення відтворення.
     *
     * @param template_sfx Шаблонний об'єкт SFX для клонування.
     * @param pos Позиція звуку у світі.
     * @param max_dist Максимальна дальність чутності.
     * @param min_dist Радіус повної гучності.
     * @param max_volume Базова гучність [0..100].
     * @return int8_t Індекс слота або -1, якщо всі слоти зайняті.
     */
    int8_t playOneShot(const SFX& template_sfx,
                       const Vec3& pos,
                       float max_dist = 24.0f,
                       float min_dist = 2.0f,
                       uint8_t max_volume = 80);

    /**
     * @brief Встановлює загальну гучність усіх звуків сцени (проксі до SfxPlayer).
     *
     * @param volume Загальна гучність [0..100].
     */
    void setMasterVolume(uint8_t volume);

    /**
     * @brief Повертає поточну загальну гучність сцени.
     *
     * @return uint8_t Гучність у відсотках [0..100].
     */
    uint8_t getMasterVolume() const;

    /**
     * @brief Змінює базову гучність окремого 3D-джерела звуку.
     *
     * @param slot Індекс слота, повернутий addSource().
     * @param volume Нова максимальна гучність [0..100].
     */
    void setSourceVolume(int8_t slot, uint8_t volume);

    /**
     * @brief Повертає вказівник на джерело за індексом (для оновлення позиції рухомих об'єктів).
     *
     * @param slot Індекс слота, повернутий addSource().
     * @return SoundSource3D* Вказівник на джерело або nullptr, якщо слот неактивний.
     */
    SoundSource3D* getSource(int8_t slot);

    /**
     * @brief Зупиняє та видаляє джерело звуку за індексом.
     *
     * @param slot Індекс слота.
     */
    void removeSource(int8_t slot);

    /**
     * @brief Зупиняє та видаляє всі просторові джерела звуку.
     */
    void clear();

    /**
     * @brief Оновлює гучність і стереопанораму всіх активних 3D-джерел відносно камери-слухача.
     * Викликається автоматично сценою IGameScene3D щокадру.
     *
     * @param listener Активна камера сцени.
     */
    void update(const Camera3D& listener);

    /**
     * @brief Повертає кількість активних просторових джерел звуку.
     *
     * @return uint8_t Кількість активних слотів.
     */
    uint8_t getActiveCount() const;

  private:
    SfxPlayer& _sfx_player;
    SoundSource3D _sources[config3d::MAX_SOUND_SOURCES]{};
    Vec3 _last_listener_pos{};
    Vec3 _last_listener_right{1.0f, 0.0f, 0.0f};
    bool _has_listener{false};
  };
}  // namespace pixeler
