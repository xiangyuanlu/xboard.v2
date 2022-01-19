#pragma once
#include "spots_commands_builder.h"

class ModbusSpotsCommands : public ISpotsCommandsBuilder
{
public:
  ModbusSpotsCommands(){};
  ~ModbusSpotsCommands(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> board_template,
                         std::shared_ptr<Board> board) override;

private:
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template,
                          std::shared_ptr<Board> board);

  bool parseCommand(int addr, std::string protocol,
                    const std::vector<std::vector<std::string>> &cmd,
                    std::list<std::shared_ptr<Command>> &commands);
  bool validateSpotInfo(Spot &spot);
};