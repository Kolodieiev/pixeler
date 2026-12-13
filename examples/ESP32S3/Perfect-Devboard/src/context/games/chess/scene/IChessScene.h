#pragma once

#include "../obj/Board.h"
#include "game/2D/IGameScene2D.h"
#include "widget/text/Label.h"

namespace chess
{
  using namespace pixeler;

  class IChessScene : public IGameScene2D
  {
  public:
    /**
     * @brief Створює дошку та розставляє фігури для нової партії.
     *
     * @param[in,out] stored_objs Буфер обміну даними між сценами.
     * @param is_singleplayer Чи повертати дошку для кожного гравця на одному пристрої.
     * @param is_white Чи показувати дошку з боку білих за фіксованої орієнтації.
     */
    explicit IChessScene(DataStream& stored_objs, bool is_singleplayer, bool is_white);

    /** @brief Звільняє підпис партії та камеру, якими не володіє базова сцена. */
    ~IChessScene() override;

    /** @brief Оновлює сцену й малює ходи, курсор та стан партії. */
    void update() override;

  protected:
    /**
     * @brief Обробляє спрацювання ігрового тригера.
     *
     * @param id Ідентифікатор тригера.
     */
    void onTriggered(uint16_t id) override = 0;

    /** @brief Додає нерухоме зображення дошки до тла сцени. */
    void buildTerrain();

    /** @brief Створює фігури обох кольорів і розставляє їх на дошці. */
    void prepareBoard();

    /** @brief Реєструє спрайти фігур та службових об'єктів сцени. */
    void createSpriteTemplates();

    /** @brief Переміщує курсор угору з переходом на нижній ряд. */
    void moveCursorUp();

    /** @brief Переміщує курсор униз з переходом на верхній ряд. */
    void moveCursorDown();

    /** @brief Переміщує курсор ліворуч з переходом на правий край. */
    void moveCursorLeft();

    /** @brief Переміщує курсор праворуч з переходом на лівий край. */
    void moveCursorRight();

    /** @brief Вибирає фігуру або виконує дозволений хід на клітинку під курсором. */
    void handleOkClick();

    /** @brief Скасовує вибір фігури та підсвічування ходів. */
    void clearCurrSelect();

    Board _board;

  private:
    /**
     * @brief Створює однакову кількість білих і чорних фігур заданого типу.
     *
     * @tparam T Тип шахової фігури.
     * @param count Кількість фігур кожного кольору.
     */
    template <typename T>
    void addPieces(uint8_t count);

    std::vector<Position> _possible_moves;
    Label* _message_label;
    const char* _last_message{nullptr};
    uint16_t _cur_x{0};
    uint16_t _cur_y;
    uint16_t _selected_x{0};
    uint16_t _selected_y{0};
    const bool _IS_WHITE;
    const bool _IS_SINGLEPLAYER;
  };
}  // namespace chess
