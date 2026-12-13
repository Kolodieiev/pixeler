#include "Board.h"

#include "IPiece.h"
#include "king/KingObj.h"
#include "pawn/PawnObj.h"
#include "rook/RookObj.h"

namespace chess
{
  static constexpr uint16_t BOARD_SIDE{8};
  static constexpr uint16_t LAST_INDEX{BOARD_SIDE - 1};
  static constexpr uint16_t INVALID_COORDINATE{999};
  static constexpr uint16_t SHORT_ROOK_COLUMN{2};
  static constexpr uint16_t LONG_ROOK_COLUMN{4};
  static constexpr int16_t HALF_TURN{180};
  static constexpr int32_t CHESS_MATE_SCORE{100000};
  static constexpr int32_t PAWN_VALUE{100};
  static constexpr int32_t KNIGHT_VALUE{320};
  static constexpr int32_t BISHOP_VALUE{330};
  static constexpr int32_t ROOK_VALUE{500};
  static constexpr int32_t QUEEN_VALUE{900};
  static constexpr TypeID BACK_RANK[BOARD_SIDE]{
      TYPE_ROOK, TYPE_KNIGHT, TYPE_BISHOP, TYPE_KING, TYPE_QUEEN, TYPE_BISHOP, TYPE_KNIGHT, TYPE_ROOK};

  Board::Board(uint16_t x_glob_offset,
               uint16_t y_glob_offset,
               uint16_t x_loc_offset,
               uint16_t y_loc_offset,
               uint16_t square_size,
               uint16_t piece_size,
               bool is_singleplayer,
               bool is_white)
      : _X_GLOB_OFFSET{x_glob_offset},
        _Y_GLOB_OFFSET{y_glob_offset},
        _X_LOC_OFFSET{x_loc_offset},
        _Y_LOC_OFFSET{y_loc_offset},
        _SQUARE_SIZE{square_size},
        _PIECE_SIZE{piece_size},
        _IS_SINGLEPLAYER{is_singleplayer},
        _IS_WHITE{is_white}
  {
    _pieces.reserve(4 * BOARD_SIDE);
  }

  void Board::addPiece(IPiece* piece)
  {
    _pieces.push_back(piece);
  }

  void Board::reset()
  {
    _is_white_turn = true;
    _is_checkmate = false;
    _is_stalemate = false;
    _last_move = {};

    for (auto& row : _board)
      for (auto& square : row)
        square = nullptr;

    std::vector<bool> used(_pieces.size(), false);
    const auto place = [&](TypeID type, bool white, uint16_t row, uint16_t col)
    {
      IPiece* piece = findFreePiece(type, white, used);
      if (!piece)
        return;

      _board[row][col] = piece;
      positionPiece(piece, row, col);
    };

    for (uint16_t col = 0; col < BOARD_SIDE; ++col)
    {
      place(BACK_RANK[col], false, 0, col);
      place(TYPE_PAWN, false, 1, col);
      place(BACK_RANK[col], true, LAST_INDEX, col);
      place(TYPE_PAWN, true, LAST_INDEX - 1, col);
    }

    if (!_IS_SINGLEPLAYER && !_IS_WHITE)
      for (IPiece* piece : _pieces)
        piece->setSpriteAngle(HALF_TURN);
  }

  std::vector<Position> Board::getPossibleMoves(uint16_t x, uint16_t y) const
  {
    const Position pos = convertToGridPos(x, y);
    IPiece* piece = _board[pos.y][pos.x];

    if (piece == nullptr || piece->isWhite() != _is_white_turn)
      return {};

    std::vector<Position> moves = piece->getPossibleMoves(*this);
    if (moves.empty())
      return moves;

    const bool is_king = piece->getTypeID() == TYPE_KING;
    const Position king_pos = is_king ? pos : getKingPos(_is_white_turn);
    const bool is_pawn = piece->getTypeID() == TYPE_PAWN && !static_cast<const PawnObj*>(piece)->isQueen();

    size_t legal_count = 0;
    for (const Position move : moves)
    {
      IPiece* original_to = _board[move.y][move.x];
      if (original_to && original_to->getTypeID() == TYPE_KING)
        continue;

      const bool is_castling = is_king && abs(move.x - pos.x) == 2;
      if (is_castling)
      {
        const uint16_t rook_col = move.x < pos.x ? 0 : LAST_INDEX;
        const RookObj* rook = static_cast<const RookObj*>(_board[pos.y][rook_col]);
        if (static_cast<const KingObj*>(piece)->isMoved() || rook->isMoved() ||
            isSquareAttacked(pos.x, pos.y, _is_white_turn))
          continue;
      }

      const bool is_en_passant = is_pawn && move.x != pos.x && !original_to;
      IPiece* captured_pawn = is_en_passant ? _board[pos.y][move.x] : nullptr;

      // Під час рокіровки перевіряємо проміжну клітинку до встановлення короля на кінцеву.
      _board[pos.y][pos.x] = nullptr;
      const bool crosses_check = is_castling && isSquareAttacked((pos.x + move.x) / 2, pos.y, _is_white_turn);
      _board[move.y][move.x] = piece;
      if (is_en_passant)
        _board[pos.y][move.x] = nullptr;

      const Position check_pos = is_king ? move : king_pos;
      const bool legal = !crosses_check && !isSquareAttacked(check_pos.x, check_pos.y, _is_white_turn);

      _board[pos.y][pos.x] = piece;
      _board[move.y][move.x] = original_to;
      if (is_en_passant)
        _board[pos.y][move.x] = captured_pawn;

      if (legal)
        moves[legal_count++] = convertToScreenPos(move.x, move.y);
    }

    moves.resize(legal_count);
    return moves;
  }

  Position Board::getKingPos(bool white_king) const
  {
    for (uint16_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (uint16_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* piece = _board[y][x];
        if (piece && piece->getTypeID() == TYPE_KING && piece->isWhite() == white_king)
          return {x, y};
      }
    }

    return {INVALID_COORDINATE, INVALID_COORDINATE};
  }

  bool Board::isSquareAttacked(uint16_t square_x, uint16_t square_y, bool is_white_piece) const
  {
    for (int32_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (int32_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* enemy = _board[y][x];
        if (!enemy || enemy->isWhite() == is_white_piece)
          continue;

        if (enemy->getTypeID() == TYPE_PAWN && !static_cast<const PawnObj*>(enemy)->isQueen())
        {
          const int32_t direction = enemy->isWhite() ? -1 : 1;
          if (square_y == y + direction && abs(square_x - x) == 1)
            return true;

          continue;
        }

        if (enemy->getTypeID() == TYPE_KING)
        {
          if (abs(square_x - x) <= 1 && abs(square_y - y) <= 1)
            return true;

          continue;
        }

        for (const Position& move : enemy->getPossibleMoves(*this))
          if (move.x == square_x && move.y == square_y)
            return true;
      }
    }

    return false;
  }

  void Board::updateGameStatus()
  {
    _is_checkmate = false;
    _is_stalemate = false;
    for (uint16_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (uint16_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* piece = _board[y][x];
        if (!piece || piece->isWhite() != _is_white_turn)
          continue;

        const Position pos = convertToScreenPos(x, y);
        if (!getPossibleMoves(pos.x, pos.y).empty())
        {
          checkInsufficientMaterial();
          return;
        }
      }
    }

    const Position king = getKingPos(_is_white_turn);
    _is_checkmate = isSquareAttacked(king.x, king.y, _is_white_turn);
    _is_stalemate = !_is_checkmate;
  }

  void Board::checkInsufficientMaterial()
  {
    // TODO: Повторення позиції та 50 ходів без взяття чи руху пішака зараз
    // не дають змоги заявити нічию. Потрібні історія позицій, лічильник півходів
    // і узгоджена дія гравця в локальній та мережевій сценах.
    if (_pieces.size() > 4)
      return;

    int32_t bishop_color = -1;
    for (uint16_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (uint16_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* piece = _board[y][x];
        if (!piece || piece->getTypeID() == TYPE_KING)
          continue;

        if (piece->getTypeID() == TYPE_KNIGHT && _pieces.size() == 3)
          continue;

        if (piece->getTypeID() != TYPE_BISHOP)
          return;

        const int32_t color = (x + y) % 2;
        if (bishop_color != -1 && bishop_color != color)
          return;

        bishop_color = color;
      }
    }

    _is_stalemate = true;
  }

  void Board::destroyPiece(uint16_t y_pos, uint16_t x_pos)
  {
    IPiece* piece = _board[y_pos][x_pos];

    for (size_t i = 0; i < _pieces.size(); ++i)
    {
      if (_pieces[i] == piece)
      {
        _pieces[i] = _pieces.back();
        _pieces.pop_back();
        break;
      }
    }

    piece->destroy();
    _board[y_pos][x_pos] = nullptr;
  }

  const IPiece* Board::getPieceAt(uint8_t grid_x, uint8_t grid_y) const
  {
    return _board[grid_y][grid_x];
  }

  bool Board::isWhiteTurn() const
  {
    return _is_white_turn;
  }

  bool Board::isCheckmate() const
  {
    return _is_checkmate;
  }

  bool Board::isStalemate() const
  {
    return _is_stalemate;
  }

  void Board::positionPiece(IPiece* piece, uint32_t row, uint32_t col) const
  {
    const uint16_t x = _X_LOC_OFFSET + (col * _SQUARE_SIZE) + (_SQUARE_SIZE - _PIECE_SIZE) / 2;
    const uint16_t y = _Y_LOC_OFFSET + (row * _SQUARE_SIZE) + (_SQUARE_SIZE - _PIECE_SIZE) / 2;
    piece->setPos(x, y);
  }

  IPiece* Board::findFreePiece(TypeID type, bool white, std::vector<bool>& used)
  {
    for (size_t i = 0; i < _pieces.size(); ++i)
    {
      if (!used[i] && _pieces[i]->getTypeID() == type && _pieces[i]->isWhite() == white)
      {
        used[i] = true;
        return _pieces[i];
      }
    }
    return nullptr;
  }

  Position Board::convertToScreenPos(uint16_t grid_x, uint16_t grid_y) const
  {
    const uint16_t screen_x = grid_x * _SQUARE_SIZE + _X_GLOB_OFFSET;
    const uint16_t screen_y = grid_y * _SQUARE_SIZE + _Y_GLOB_OFFSET;
    return {screen_x, screen_y};
  }

  Position Board::convertToGridPos(uint16_t screen_x, uint16_t screen_y) const
  {
    uint16_t grid_x = (screen_x - _X_GLOB_OFFSET) / _SQUARE_SIZE;
    uint16_t grid_y = (screen_y - _Y_GLOB_OFFSET) / _SQUARE_SIZE;

    if (grid_x > LAST_INDEX)
      grid_x = LAST_INDEX;

    if (grid_y > LAST_INDEX)
      grid_y = LAST_INDEX;

    return {grid_x, grid_y};
  }

  const Board::LastMove& Board::getLastMove() const
  {
    return _last_move;
  }

  int32_t Board::__evaluateMove(Position from, Position to, uint8_t depth)
  {
    return evaluateMove(from, to, depth, -CHESS_MATE_SCORE, CHESS_MATE_SCORE);
  }

  int32_t Board::evaluateMove(Position from, Position to, uint8_t depth, int32_t alpha, int32_t beta)
  {
    from = convertToGridPos(from.x, from.y);
    to = convertToGridPos(to.x, to.y);
    IPiece* piece = _board[from.y][from.x];
    IPiece* captured = _board[to.y][to.x];
    const LastMove last_move = _last_move;
    const uint16_t type = piece->getTypeID();
    const bool pawn = type == TYPE_PAWN && !static_cast<const PawnObj*>(piece)->isQueen();
    const bool en_passant = pawn && from.x != to.x && !captured;
    const bool castle = type == TYPE_KING && abs(from.x - to.x) == 2;
    const bool promotion = pawn && (to.y == 0 || to.y == LAST_INDEX);

    ICastlable* castlable = nullptr;
    if (type == TYPE_KING)
      castlable = static_cast<KingObj*>(piece);
    else if (type == TYPE_ROOK)
      castlable = static_cast<RookObj*>(piece);

    const bool was_moved = castlable && castlable->isMoved();
    if (castlable)
      castlable->markMoved();

    IPiece* captured_pawn = en_passant ? _board[from.y][to.x] : nullptr;
    if (en_passant)
      _board[from.y][to.x] = nullptr;

    RookObj* rook = nullptr;
    bool rook_was_moved = false;
    const uint16_t rook_from = to.x < from.x ? 0 : LAST_INDEX;
    const uint16_t rook_to = to.x < from.x ? SHORT_ROOK_COLUMN : LONG_ROOK_COLUMN;
    if (castle)
    {
      rook = static_cast<RookObj*>(_board[from.y][rook_from]);
      rook_was_moved = rook->isMoved();
      rook->markMoved();
      _board[from.y][rook_from] = nullptr;
      _board[from.y][rook_to] = rook;
      positionPiece(rook, from.y, rook_to);
    }

    _board[from.y][from.x] = nullptr;
    _board[to.y][to.x] = piece;
    positionPiece(piece, to.y, to.x);
    if (promotion)
      static_cast<PawnObj*>(piece)->turnIntoQueen();

    const uint16_t moved_type = type == TYPE_PAWN && !pawn ? TYPE_QUEEN : type;
    _last_move = {from.x, from.y, to.x, to.y, moved_type};
    _is_white_turn = !_is_white_turn;

    const int32_t score = evaluatePosition(depth, alpha, beta);

    _is_white_turn = !_is_white_turn;
    _last_move = last_move;

    if (promotion)
      static_cast<PawnObj*>(piece)->restorePawn();

    _board[from.y][from.x] = piece;
    _board[to.y][to.x] = captured;
    positionPiece(piece, from.y, from.x);
    if (en_passant)
      _board[from.y][to.x] = captured_pawn;

    if (castle)
    {
      _board[from.y][rook_from] = rook;
      _board[from.y][rook_to] = nullptr;
      positionPiece(rook, from.y, rook_from);
      rook->setMoved(rook_was_moved);
    }

    if (castlable)
      castlable->setMoved(was_moved);

    return score;
  }

  int32_t Board::evaluatePosition(uint8_t depth, int32_t alpha, int32_t beta)
  {
    int32_t material = 0;
    bool has_move = false;
    int32_t best = _is_white_turn ? CHESS_MATE_SCORE : -CHESS_MATE_SCORE;
    for (uint8_t y = 0; y < BOARD_SIDE; ++y)
    {
      for (uint8_t x = 0; x < BOARD_SIDE; ++x)
      {
        const IPiece* piece = _board[y][x];
        if (!piece)
          continue;

        int32_t value = 0;
        switch (piece->getTypeID())
        {
          case TYPE_PAWN: value = static_cast<const PawnObj*>(piece)->isQueen() ? QUEEN_VALUE : PAWN_VALUE; break;
          case TYPE_KNIGHT: value = KNIGHT_VALUE; break;
          case TYPE_BISHOP: value = BISHOP_VALUE; break;
          case TYPE_ROOK: value = ROOK_VALUE; break;
          case TYPE_QUEEN: value = QUEEN_VALUE; break;
        }

        const bool white = piece->isWhite();
        material += white ? -value : value;
        if (white != _is_white_turn || (depth == 0 && has_move))
          continue;

        const Position from = convertToScreenPos(x, y);
        for (const Position& to : getPossibleMoves(from.x, from.y))
        {
          has_move = true;
          if (depth == 0)
            break;

          const int32_t score = evaluateMove(from, to, depth - 1, alpha, beta);
          if (_is_white_turn)
          {
            if (score < best)
              best = score;
            if (best < beta)
              beta = best;
          }
          else
          {
            if (score > best)
              best = score;
            if (best > alpha)
              alpha = best;
          }

          if (alpha >= beta)
            return best;
        }
      }
    }

    if (!has_move)
    {
      const Position king = getKingPos(_is_white_turn);
      if (isSquareAttacked(king.x, king.y, _is_white_turn))
        return _is_white_turn ? CHESS_MATE_SCORE : -CHESS_MATE_SCORE;

      return 0;
    }

    return depth ? best : material;
  }

  void Board::movePiece(uint16_t x_from, uint16_t y_from, uint16_t x_to, uint16_t y_to)
  {
    const Position from = convertToGridPos(x_from, y_from);
    const Position to = convertToGridPos(x_to, y_to);
    IPiece* piece = _board[from.y][from.x];
    if (!piece || piece->isWhite() != _is_white_turn)
      return;

    const uint16_t type = piece->getTypeID();
    const bool pawn = type == TYPE_PAWN && !static_cast<const PawnObj*>(piece)->isQueen();
    if (_board[to.y][to.x])
      destroyPiece(to.y, to.x);
    else if (pawn && from.x != to.x)
      destroyPiece(from.y, to.x);

    if (type == TYPE_KING && abs(from.x - to.x) == 2)
    {
      const uint16_t rook_from = to.x < from.x ? 0 : LAST_INDEX;
      const uint16_t rook_to = to.x < from.x ? SHORT_ROOK_COLUMN : LONG_ROOK_COLUMN;
      RookObj* rook = static_cast<RookObj*>(_board[from.y][rook_from]);
      _board[from.y][rook_from] = nullptr;
      _board[from.y][rook_to] = rook;
      rook->markMoved();
      positionPiece(rook, from.y, rook_to);
    }

    _board[from.y][from.x] = nullptr;
    _board[to.y][to.x] = piece;
    if (type == TYPE_ROOK)
      static_cast<RookObj*>(piece)->markMoved();
    else if (type == TYPE_KING)
      static_cast<KingObj*>(piece)->markMoved();

    // TODO: На останній горизонталі пішак автоматично стає ферзем. Для вибору
    // іншої фігури потрібні діалог, підтримка в PawnObj та передача вибору
    // мережевим гравцям, інакше їхні позиції розійдуться.
    if (pawn && (to.y == 0 || to.y == LAST_INDEX))
      static_cast<PawnObj*>(piece)->turnIntoQueen();

    const uint16_t moved_type = type == TYPE_PAWN && !pawn ? TYPE_QUEEN : type;
    _last_move = {from.x, from.y, to.x, to.y, moved_type};
    positionPiece(piece, to.y, to.x);
    _is_white_turn = !_is_white_turn;
    updateGameStatus();

    if (_IS_SINGLEPLAYER)
    {
      const int16_t angle = _is_white_turn ? 0 : HALF_TURN;
      for (IPiece* remaining : _pieces)
        remaining->setSpriteAngle(angle);
    }
  }
}  // namespace chess
