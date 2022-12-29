#include "iec61850basebusiness.h"

#include "../iec61850_board.h"
#include "iec61850model.h"
XbrotherStatus IEC61850baseBusiness::getBoardStatus() {
  auto board = this->model->board;
  auto iec61850_board = static_cast<IEC61850Board*>(board);
  return iec61850_board->iec61850status_;
}