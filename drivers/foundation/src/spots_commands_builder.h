#pragma once
#include <thread>

#include "board.h"
#include "load_template.h"
class ISpotsCommandsBuilder {
 public:
  ISpotsCommandsBuilder(){};

  virtual ~ISpotsCommandsBuilder(){};

  virtual int BuildSpotsCommands(std::shared_ptr<BoardTemplate> board_template,
                                 std::shared_ptr<Board> board) = 0;
};
