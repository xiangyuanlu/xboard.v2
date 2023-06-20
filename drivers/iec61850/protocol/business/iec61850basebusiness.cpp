#include "iec61850basebusiness.h"

#include "../iec61850_board.h"
#include "iec61850model.h"

XbrotherStatus IEC61850baseBusiness::getBoardStatus() {
  auto temBoard = model.lock()->board.lock();
  if (temBoard == nullptr) return XbrotherStatus::UnKown;
  return temBoard->status_.Value();
}