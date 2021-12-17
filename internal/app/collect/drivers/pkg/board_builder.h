
#pragma once
#include "board.h"
#include "spots_commands_builder.h"
class BoardBuilder
{
public:
  std::shared_ptr<Board> Build(std::shared_ptr<BoardInfo> info);

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder);

private:
  std::shared_ptr<ISpotsCommandsBuilder> builder_;
};
