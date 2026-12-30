#pragma once

#include <vector>

#include "Board.h"
#include "IMoveStrategy.h"
#include "lib/game/2D/IGameObject2D.h"

using namespace pixeler;

namespace chess
{
  class IPiece : public IGameObject2D
  {
  public:
    /**
     * @brief Створює білу фігуру з переданою стратегією руху.
     *
     * @param id Ідентифікатор об'єкта.
     * @param[in,out] game_scene Сцена, якій належить фігура.
     * @param[in,out] audio Програвач звукових ефектів сцени.
     * @param type_id Тип фігури та її шаблону спрайта.
     * @param movement Стратегія руху, яка переходить у власність фігури.
     */
    explicit IPiece(uint32_t id, IGameScene2D& game_scene, SfxPlayer& audio, uint16_t type_id, IMoveStrategy* movement);

    /** @brief Видаляє поточну стратегію руху фігури. */
    ~IPiece() override = 0;

    /**
     * @brief Обчислює ходи фігури до перевірки безпеки власного короля.
     *
     * @param board Поточна позиція на дошці.
     * @return Клітинки призначення в координатах сітки.
     */
    std::vector<Position> getPossibleMoves(const Board& board) const;

    /** @brief Залишає позицію фігури під керуванням дошки. */
    void __update() override;

    /**
     * @brief Не записує окремого стану фігури.
     *
     * @param[out] ds Потік збереження.
     */
    void serialize(DataStream& ds) const override;

    /**
     * @brief Не зчитує окремого стану фігури.
     *
     * @param[in,out] ds Потік збереженого стану.
     */
    void deserialize(DataStream& ds) override;

    /**
     * @brief Повертає розмір збереженого стану фігури.
     *
     * @return Завжди 0 байтів.
     */
    size_t getDataSize() const override;

    /**
     * @brief Встановлює колір фігури та відповідне базове зображення.
     *
     * @param is_white true для білих, false для чорних.
     */
    void setIsWhite(bool is_white);

    /**
     * @brief Визначає колір фігури.
     *
     * @return true для білої фігури, false для чорної.
     */
    bool isWhite() const;

    /** @brief Позначає фігуру для видалення під час оновлення сцени. */
    void destroy();

    /**
     * @brief Повертає зображення фігури.
     *
     * @param angle Кут повороту в градусах.
     */
    void setSpriteAngle(int16_t angle);

  protected:
    IMoveStrategy* _movement;

  private:
    bool _is_white{true};
  };
}  // namespace chess
