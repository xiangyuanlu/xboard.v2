#pragma once
#include "iec61850_board.h"
#include "spots_commands_builder.h"

class IEC61850CommandBuilder : public ISpotsCommandsBuilder {
 public:
  IEC61850CommandBuilder(){};
  virtual ~IEC61850CommandBuilder(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) override;

 private:
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template, std::shared_ptr<Board> board);
};