
#pragma once
#include "board.h"
#include "spots_commands_builder.h"
class BoardBuilder {
 public:
  std::shared_ptr<Board> Build(std::shared_ptr<BoardInfo> info) {
    std::shared_ptr<Board> board = make_shared<Board>();
    board->board_info_ = info;

    //判断是否模板设备，如果是模板设备
    std::shared_ptr<BoardTemplate> t = make_shared<BoardTemplate>();
    LoadManager::Load(info->board_type, info->is_template_board, t);
    builder_->BuildSpotsCommands(t, board);

    return board;
  };

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) {
    builder_ = builder;
  };

 private:
  std::shared_ptr<ISpotsCommandsBuilder> builder_;
};
