
#pragma once
#include ""
#include "board.h"
class BoardBuilder {
 public:
  static std::shared_ptr<Board> Build(std::shared_ptr<BoardInfo> boardInfo) {
    std::shared_ptr<Board> board;
    board->board_info_ = boardInfo;

    //判断是否模板设备，如果是模板设备
    std::shared_ptr<BoardTemplate> t;
    LoadManager::Load(boardInfo->board_type, boardInfo->is_template_board, t);
    builder_->BuildSpotsCommands(t, board);

    return board;
  };

  static void SetSpotsCommandsBuilder(
      std::shared_ptr<ISpotsCommandsBuilder> builder);

  static std::shared_ptr<ISpotsCommandsBuilder> builder_;
}
