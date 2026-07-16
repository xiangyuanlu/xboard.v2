#include "iec61850basebusiness.h"

#include "../iec61850_board.h"
#include "iec61850model.h"

XbrotherStatus IEC61850baseBusiness::getBoardStatus() {
  auto temBoard = model.lock()->board.lock();
  if (temBoard == nullptr) return XbrotherStatus::UnKown;
  return temBoard->status_.Value();
}

bool IEC61850baseBusiness::IsBoardInMaintenance() {
  auto temModel = model.lock();
  if (!temModel) return false;
  auto temBoard = temModel->board.lock();
  if (!temBoard) return false;
  return temBoard->status_.IsInMaintenance();
}