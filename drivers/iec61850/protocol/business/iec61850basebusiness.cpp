#include "iec61850basebusiness.h"

#include "../iec61850_board.h"
#include "iec61850model.h"

XbrotherStatus IEC61850baseBusiness::getBoardStatus() {
  auto temModel = model.lock();
  if (!temModel) return XbrotherStatus::UnKown;
  auto temBoard = temModel->board.lock();
  if (!temBoard) return XbrotherStatus::UnKown;
  return temBoard->status_.Value();
}