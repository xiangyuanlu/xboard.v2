#pragma once
#include <thread>

#include "../../../../../pkg/template/load_template.h"
#include "board.h"
class ISpotsCommandsBuilder {
 public:
  virtual int BuildSpotsCommands(std::shared_ptr<BoardTemplate> t,
                                 std::shared_ptr<Board> board);
}
