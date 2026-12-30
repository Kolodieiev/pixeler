#pragma once

#include <cstdint>
#include <vector>

#include "TypeID.h"

namespace chess
{
  class IPiece;

  struct Position
  {
    uint16_t x{0};
    uint16_t y{0};
  };

  class Board
  {
  public:
    struct LastMove
    {
      uint16_t from_x{999};
      uint16_t from_y{999};
      uint16_t to_x{999};
      uint16_t to_y{999};
      uint16_t piece_type{TYPE_NONE};
    };

    /**
     * @brief Задає розміри та орієнтацію шахової дошки.
     *
     * @param x_glob_offset Початок сітки курсора по горизонталі.
     * @param y_glob_offset Початок сітки курсора по вертикалі.
     * @param x_loc_offset Ліва межа поля для спрайтів.
     * @param y_loc_offset Верхня межа поля для спрайтів.
     * @param square_size Сторона клітинки в пікселях.
     * @param piece_size Сторона спрайта в пікселях.
     * @param is_singleplayer Чи повертати дошку після кожного ходу.
     * @param is_white Чи показувати дошку з боку білих за фіксованої орієнтації.
     */
    explicit Board(uint16_t x_glob_offset,
                   uint16_t y_glob_offset,
                   uint16_t x_loc_offset,
                   uint16_t y_loc_offset,
                   uint16_t square_size,
                   uint16_t piece_size,
                   bool is_singleplayer,
                   bool is_white);
    /** @brief Звільняє список вказівників на фігури, якими володіє сцена. */
    ~Board() = default;

    /**
     * @brief Реєструє фігуру для початкової розстановки.
     *
     * @param[in,out] piece Фігура шахової сцени.
     */
    void addPiece(IPiece* piece);

    /** @brief Розставляє зареєстровані фігури на початку партії. */
    void reset();

    /**
     * @brief Визначає чергу ходу.
     *
     * @return true для білих, false для чорних.
     */
    bool isWhiteTurn() const;

    /**
     * @brief Перевіряє наявність мату.
     *
     * @return true у разі мату, false в інших позиціях.
     */
    bool isCheckmate() const;

    /**
     * @brief Перевіряє нічию через пат або недостатність матеріалу.
     *
     * @return true за наявності такої нічиєї, false інакше.
     */
    bool isStalemate() const;

    /**
     * @brief Відбирає ходи, які не залишають власного короля під шахом.
     *
     * @param x Екранна координата фігури по горизонталі.
     * @param y Екранна координата фігури по вертикалі.
     * @return Екранні позиції допустимих ходів у порядку стратегії фігури.
     */
    std::vector<Position> getPossibleMoves(uint16_t x, uint16_t y) const;

    /**
     * @brief Повертає вміст клітинки.
     *
     * @param grid_x Індекс стовпця від 0 до 7.
     * @param grid_y Індекс рядка від 0 до 7.
     * @return Фігура або nullptr для порожньої клітинки.
     */
    const IPiece* getPieceAt(uint8_t grid_x, uint8_t grid_y) const;

    /**
     * @brief Виконує хід зі списку допустимих і визначає стан партії.
     *
     * @param x_from Початкова екранна координата X.
     * @param y_from Початкова екранна координата Y.
     * @param x_to Кінцева екранна координата X.
     * @param y_to Кінцева екранна координата Y.
     */
    void movePiece(uint16_t x_from, uint16_t y_from, uint16_t x_to, uint16_t y_to);

    /**
     * @brief Перетворює клітинку на позицію курсора.
     *
     * @param grid_x Стовпець.
     * @param grid_y Рядок.
     * @return Екранна позиція в пікселях.
     */
    Position convertToScreenPos(uint16_t grid_x, uint16_t grid_y) const;

    /**
     * @brief Визначає клітинку за екранною позицією.
     *
     * @param screen_x Горизонтальна координата в пікселях.
     * @param screen_y Вертикальна координата в пікселях.
     * @return Стовпець та рядок сітки.
     */
    Position convertToGridPos(uint16_t screen_x, uint16_t screen_y) const;

    /**
     * @brief Надає дані для перевірки взяття на проході.
     *
     * @return Останній хід у координатах сітки або запис із TYPE_NONE до першого ходу.
     */
    const LastMove& getLastMove() const;

    /**
     * @brief Оцінює допустимий хід без зміни стану партії.
     *
     * @param from Початкова екранна позиція.
     * @param to Кінцева екранна позиція.
     * @param depth Кількість наступних півходів для аналізу.
     * @return Оцінка позиції на користь чорних.
     */
    int32_t __evaluateMove(Position from, Position to, uint8_t depth);

  private:
    /**
     * @brief Центрує спрайт у клітинці.
     *
     * @param[in,out] piece Фігура, яку треба перемістити.
     * @param row Рядок.
     * @param col Стовпець.
     */
    void positionPiece(IPiece* piece, uint32_t row, uint32_t col) const;

    /**
     * @brief Вибирає ще не розставлену фігуру.
     *
     * @param type Тип фігури.
     * @param white Чи потрібна біла фігура.
     * @param[in,out] used Позначки вже розставлених фігур.
     * @return Знайдена фігура або nullptr за її відсутності.
     */
    IPiece* findFreePiece(TypeID type, bool white, std::vector<bool>& used);

    /**
     * @brief Знаходить короля на дошці.
     *
     * @param white_king Чи шукати білого короля.
     * @return Клітинка короля або недійсна позиція за його відсутності.
     */
    Position getKingPos(bool white_king) const;

    /**
     * @brief Перевіряє атаку суперника на клітинку.
     *
     * @param square_x Стовпець.
     * @param square_y Рядок.
     * @param is_white_piece Колір сторони, що захищається.
     * @return true, якщо суперник атакує клітинку, false інакше.
     */
    bool isSquareAttacked(uint16_t square_x, uint16_t square_y, bool is_white_piece) const;

    /** @brief Визначає мат або пат за відсутності допустимих ходів. */
    void updateGameStatus();

    /** @brief Фіксує нічию за недостатності матеріалу. */
    void checkInsufficientMaterial();

    /**
     * @brief Вилучає взяту фігуру з дошки й позначає її для видалення сценою.
     *
     * @param y_pos Рядок.
     * @param x_pos Стовпець.
     */
    void destroyPiece(uint16_t y_pos, uint16_t x_pos);

    /**
     * @brief Оцінює позицію або найкраще продовження для сторони, що ходить.
     *
     * @param depth Кількість півходів для аналізу.
     * @param alpha Нижня межа оцінки.
     * @param beta Верхня межа оцінки.
     * @return Оцінка позиції на користь чорних.
     */
    int32_t evaluatePosition(uint8_t depth, int32_t alpha, int32_t beta);
    /**
     * @brief Тимчасово виконує та оцінює допустимий хід.
     *
     * @param from Початкова екранна позиція.
     * @param to Кінцева екранна позиція.
     * @param depth Кількість наступних півходів для аналізу.
     * @param alpha Нижня межа оцінки.
     * @param beta Верхня межа оцінки.
     * @return Оцінка позиції на користь чорних.
     */
    int32_t evaluateMove(Position from, Position to, uint8_t depth, int32_t alpha, int32_t beta);

    std::vector<IPiece*> _pieces;
    mutable IPiece* _board[8][8]{};
    LastMove _last_move;
    const uint16_t _X_GLOB_OFFSET;
    const uint16_t _Y_GLOB_OFFSET;
    const uint16_t _X_LOC_OFFSET;
    const uint16_t _Y_LOC_OFFSET;
    const uint16_t _SQUARE_SIZE;
    const uint16_t _PIECE_SIZE;

    const bool _IS_SINGLEPLAYER;
    const bool _IS_WHITE;
    bool _is_white_turn{true};
    bool _is_checkmate{false};
    bool _is_stalemate{false};
  };
}  // namespace chess
