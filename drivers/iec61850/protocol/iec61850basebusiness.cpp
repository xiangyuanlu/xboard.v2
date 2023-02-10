#include "iec61850basebusiness.h"

#include "../iec61850_board.h"
#include "iec61850model.h"

XbrotherStatus IEC61850baseBusiness::getBoardStatus() {
  auto temBoard = model.lock()->board.lock();
  if (temBoard == nullptr) return XbrotherStatus::UnKown;
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
  return iec61850_board->iec61850status_;
}