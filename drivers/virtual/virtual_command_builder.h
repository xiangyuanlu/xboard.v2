#pragma once
#include "spots_commands_builder.h"

class VirtualCommandBuilder : public ISpotsCommandsBuilder {
 public:
  VirtualCommandBuilder(){};
  virtual ~VirtualCommandBuilder(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board) override;

 private:
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template, std::shared_ptr<Board> board);
};