#include "IChessScene.h"

#include "../../../resources/colors.h"
#include "../obj/TypeID.h"
#include "../obj/bishop/BishopObj.h"
#include "../obj/bishop/bishop_img.h"
#include "../obj/king/KingObj.h"
#include "../obj/king/king_img.h"
#include "../obj/knight/KnightObj.h"
#include "../obj/knight/knight_img.h"
#include "../obj/pawn/PawnObj.h"
#include "../obj/pawn/pawn_img.h"
#include "../obj/player/CameraObj.h"
#include "../obj/queen/QueenObj.h"
#include "../obj/queen/queen_img.h"
#include "../obj/rook/RookObj.h"
#include "../obj/rook/rook_img.h"
#include "../res/board_img.h"

static constexpr char STR_WHITE_TURN[] = "Хід білих";
static constexpr char STR_BLACK_TURN[] = "Хід чорних";
static constexpr char STR_BLACK_WIN[] = "Чорні перемогли!";
static constexpr char STR_WHITE_WIN[] = "Білі перемогли!";
static constexpr char STR_STALEMATE[] = "Нічия!";

static constexpr uint16_t ID_MESSAGE{1};
static constexpr uint16_t MESSAGE_Y{10};
static constexpr uint16_t BOARD_TOP = (UI_HEIGHT - chess::SPRITE_CHESS_BOARD_SZ) / 2;
static constexpr uint16_t BOARD_BORDER{8};
static constexpr uint16_t SQUARE_SIZE{28};
static constexpr uint16_t PIECE_SIZE{26};
static constexpr uint16_t HIGHLIGHT_RADIUS{5};
static constexpr uint16_t LAST_COLUMN_X = chess::SPRITE_CHESS_BOARD_SZ - 2 * BOARD_BORDER - SQUARE_SIZE;
static constexpr uint16_t LAST_ROW_Y = BOARD_TOP + LAST_COLUMN_X;
static constexpr uint8_t BISHOPS{2};
static constexpr uint8_t KINGS{1};
static constexpr uint8_t KNIGHTS{2};
static constexpr uint8_t QUEENS{1};
static constexpr uint8_t ROOKS{2};
static constexpr uint8_t PAWNS{8};
static constexpr pixeler::SpriteGeometry PIECE_GEOMETRY{
    .width = PIECE_SIZE,
    .height = PIECE_SIZE,
    .x_pivot = PIECE_SIZE / 2,
    .y_pivot = PIECE_SIZE / 2};

namespace chess
{
  IChessScene::IChessScene(DataStream& stored_objs, bool is_singleplayer, bool is_white)
      : IGameScene2D(stored_objs),
        _board{0,
               BOARD_TOP,
               BOARD_BORDER,
               BOARD_TOP + BOARD_BORDER,
               SQUARE_SIZE,
               PIECE_SIZE,
               is_singleplayer,
               is_white},
        _message_label{new Label(ID_MESSAGE)},
        _cur_y{BOARD_TOP},
        _IS_WHITE{is_white},
        _IS_SINGLEPLAYER{is_singleplayer}
  {
    _message_label->setTextColor(THEME_TEXT);
    _message_label->setWidth(UI_WIDTH);
    _message_label->setAlign(IWidget::ALIGN_CENTER);
    _message_label->setGravity(IWidget::GRAVITY_CENTER);
    _message_label->setFont(font_10x20);
    _message_label->setBackColor(THEME_CHESS_BOARD_BACK);
    _message_label->setPos(0, MESSAGE_Y);

    createSpriteTemplates();
    buildTerrain();
    _main_obj = createObject<CameraObj>();
    prepareBoard();
  }

  IChessScene::~IChessScene()
  {
    delete _message_label;
    delete _main_obj;
  }

  void IChessScene::update()
  {
    IGameScene2D::update();

    for (const Position& pos : _possible_moves)
      _display.drawRoundRect(pos.x + BOARD_BORDER, pos.y + BOARD_BORDER,
                             SQUARE_SIZE, SQUARE_SIZE, HIGHLIGHT_RADIUS, THEME_CHESS_MOVE);

    _display.drawRoundRect(_cur_x + BOARD_BORDER, _cur_y + BOARD_BORDER,
                           SQUARE_SIZE, SQUARE_SIZE, HIGHLIGHT_RADIUS, THEME_CHESS_CURSOR);

    const bool white_turn = _board.isWhiteTurn();
    if (!_IS_WHITE || (_IS_SINGLEPLAYER && !white_turn))
      _display.rotateDisplaySquare(0, BOARD_TOP, SPRITE_CHESS_BOARD_SZ, DisplayWrapper::ROTATE_ANGLE_180);

    // TODO: Якщо переносити підпис у SceneUI, зберегти малювання після повороту
    // дошки: IGameScene2D::update зараз викликає інтерфейс до повороту.
    const char* message;
    if (_board.isCheckmate())
      message = white_turn ? STR_BLACK_WIN : STR_WHITE_WIN;
    else if (_board.isStalemate())
      message = STR_STALEMATE;
    else
      message = white_turn ? STR_WHITE_TURN : STR_BLACK_TURN;

    if (message != _last_message)
    {
      _message_label->setText(message);
      _last_message = message;
    }

    _message_label->drawForced();
  }

  void IChessScene::buildTerrain()
  {
    const Terrain2D::ParallaxLayer board_layer =
        Terrain2D::ParallaxLayer::makeStatic(SPRITE_CHESS_BOARD,
                                             SPRITE_CHESS_BOARD_SZ,
                                             SPRITE_CHESS_BOARD_SZ,
                                             0,
                                             BOARD_TOP);
    _terrain.addParallaxLayer(board_layer);
    _terrain.setBackColor(THEME_CHESS_BOARD_BACK);
  }

  template <typename T>
  void IChessScene::addPieces(uint8_t count)
  {
    for (uint16_t i = 0; i < 2 * count; ++i)
    {
      T* piece = createObject<T>();
      addObject(*piece);
      _board.addPiece(piece);
      if (i >= count)
        piece->setIsWhite(false);
    }
  }

  void IChessScene::prepareBoard()
  {
    addPieces<BishopObj>(BISHOPS);
    addPieces<KingObj>(KINGS);
    addPieces<KnightObj>(KNIGHTS);
    addPieces<QueenObj>(QUEENS);
    addPieces<RookObj>(ROOKS);
    addPieces<PawnObj>(PAWNS);
    _board.reset();
  }

  void IChessScene::createSpriteTemplates()
  {
    registerSpriteTemplate(TYPE_NONE, {});
    registerSpriteTemplate(TYPE_BISHOP, {.img_variants = {SPRITE_BISHOP_BLACK, SPRITE_BISHOP_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
    registerSpriteTemplate(TYPE_KING, {.img_variants = {SPRITE_KING_BLACK, SPRITE_KING_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
    registerSpriteTemplate(TYPE_KNIGHT, {.img_variants = {SPRITE_KNIGHT_BLACK, SPRITE_KNIGHT_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
    registerSpriteTemplate(TYPE_PAWN, {.img_variants = {SPRITE_PAWN_BLACK, SPRITE_PAWN_WHITE, SPRITE_QUEEN_BLACK, SPRITE_QUEEN_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
    registerSpriteTemplate(TYPE_PLAYER, {});
    registerSpriteTemplate(TYPE_QUEEN, {.img_variants = {SPRITE_QUEEN_BLACK, SPRITE_QUEEN_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
    registerSpriteTemplate(TYPE_ROOK, {.img_variants = {SPRITE_ROOK_BLACK, SPRITE_ROOK_WHITE}, .geometry_variants = {PIECE_GEOMETRY}});
  }

  void IChessScene::moveCursorUp()
  {
    _cur_y = _cur_y == BOARD_TOP ? LAST_ROW_Y : _cur_y - SQUARE_SIZE;
  }

  void IChessScene::moveCursorDown()
  {
    _cur_y = _cur_y == LAST_ROW_Y ? BOARD_TOP : _cur_y + SQUARE_SIZE;
  }

  void IChessScene::moveCursorLeft()
  {
    _cur_x = _cur_x == 0 ? LAST_COLUMN_X : _cur_x - SQUARE_SIZE;
  }

  void IChessScene::moveCursorRight()
  {
    _cur_x = _cur_x == LAST_COLUMN_X ? 0 : _cur_x + SQUARE_SIZE;
  }

  void IChessScene::handleOkClick()
  {
    if (_board.isCheckmate() || _board.isStalemate())
      return;

    if (_possible_moves.empty())
    {
      _possible_moves = _board.getPossibleMoves(_cur_x, _cur_y);
      if (!_possible_moves.empty())
      {
        _selected_x = _cur_x;
        _selected_y = _cur_y;
      }

      return;
    }

    for (const Position& pos : _possible_moves)
    {
      if (pos.x != _cur_x || pos.y != _cur_y)
        continue;

      _board.movePiece(_selected_x, _selected_y, _cur_x, _cur_y);
      clearCurrSelect();
      return;
    }
  }

  void IChessScene::clearCurrSelect()
  {
    _possible_moves.clear();
  }

}  // namespace chess
