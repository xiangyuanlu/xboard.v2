
#pragma once
#include "board.h"
#include "spots_commands_builder.h"
#include "template_manager.h"
class BoardBuilder {
  private:
  BoardBuilder();
  ~BoardBuilder();

  BoardBuilder(const BoardBuilder &) = delete;
  BoardBuilder &operator=(const BoardBuilder &) = delete;

  public:
  static BoardBuilder &Instance() {
    static BoardBuilder builder_;
    return builder_;
  }

  template <typename cmdBuilder>
  std::shared_ptr<Board> Build(BoardInfo &info) {
    std::shared_ptr<Board> board = std::make_shared<Board>();
    board->board_info_ = std::make_shared<BoardInfo>(info);

    board->status_.UpdateParam(info.interrupt_rule_param);

    //判断是否模板设备，如果是模板设备
    std::shared_ptr<BoardTemplate> t = TemplateManager::Instance().GetTemplate(info.board_type);
    if (t == nullptr) return nullptr;
    auto builder_ = std::make_shared<cmdBuilder>();
    if (builder_->BuildSpotsCommands(t, board) < 0) return nullptr;

    return board;
  }
};
BoardBuilder::BoardBuilder() {}

BoardBuilder::~BoardBuilder() {}
