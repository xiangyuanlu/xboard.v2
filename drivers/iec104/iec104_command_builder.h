#pragma once
#include "spots_commands_builder.h"

class Iec104CommandBuilder : public ISpotsCommandsBuilder {
 public:
  Iec104CommandBuilder(){};
  virtual ~Iec104CommandBuilder(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                         std::shared_ptr<Board> board) override;

 private:
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template,
                          std::shared_ptr<Board> board);
  bool parseCommand(int addr, std::shared_ptr<Board> board,
                    std::shared_ptr<BoardTemplate> boardTpl);
};