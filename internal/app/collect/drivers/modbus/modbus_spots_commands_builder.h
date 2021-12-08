#pragma once
#include "../pkg/spots_commands_builder.h"

class ModbusSpotsCommands : public ISpotsCommandsBuilder {
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> t,
                         std::shared_ptr<Board> board) override;
};