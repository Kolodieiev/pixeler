#include "ICastlable.h"

namespace chess
{
  ICastlable::~ICastlable() = default;

  void ICastlable::markMoved()
  {
    _is_moved = true;
  }

  void ICastlable::setMoved(bool moved)
  {
    _is_moved = moved;
  }

  bool ICastlable::isMoved() const
  {
    return _is_moved;
  }
}  // namespace chess
