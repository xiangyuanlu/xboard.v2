#pragma once
#include "protocol/universe_command.h"
#include "spots_commands_builder.h"
class UniverseCommandBuilder : public ISpotsCommandsBuilder {
 public:
  UniverseCommandBuilder(){};
  ~UniverseCommandBuilder(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> board_template, std::shared_ptr<Board> board) override;

 private:
  std::unordered_map<std::string, std::shared_ptr<UniverseCommand>> controlCmds_;

  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template, std::shared_ptr<Board> board);
  bool parseCommand(std::shared_ptr<Board> board, std::shared_ptr<BoardTemplate> boardTpl);
  bool validateSpotInfo(Spot &spot);
};