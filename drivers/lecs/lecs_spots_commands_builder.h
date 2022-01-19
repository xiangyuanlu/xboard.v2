#pragma once
#include "../pkg/spots_commands_builder.h"

class LecsSpotsCommands : public ISpotsCommandsBuilder {
 public:
  LecsSpotsCommands(){};
  ~LecsSpotsCommands(){};
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                         std::shared_ptr<Board> board) override;

 private:
  bool validateSpotInfo(int &index,
                        std::shared_ptr<BoardTemplate> &templateinfo);
};