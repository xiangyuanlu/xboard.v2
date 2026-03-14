
#pragma once
#include "board.h"
#include "config/collect_config.h"
#include "spots_commands_builder.h"
#include "template_manager.h"
#include "log/log.h"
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
    std::string break_off_value;
    if (CollectConfig::Instance().ConfigGet("break_off_value", break_off_value) == 0 && !break_off_value.empty()) {
      board->break_off_value_ = break_off_value;
      /* code */
    }
    Info("Build board:{} loading template:{}", info.resource_id, info.board_type);
    std::shared_ptr<BoardTemplate> t = TemplateManager::Instance().GetTemplate(info.board_type);
    if (t == nullptr) {
      Error("Build board:{} template:{} not found", info.resource_id, info.board_type);
      return nullptr;
    }
    Info("Build board:{} template:{} loaded, building commands", info.resource_id, info.board_type);
    auto builder_ = std::make_shared<cmdBuilder>();
    if (builder_->BuildSpotsCommands(t, board) < 0) {
      Error("Build board:{} BuildSpotsCommands failed", info.resource_id);
      return nullptr;
    }

    return board;
  }
};
BoardBuilder::BoardBuilder() {}

BoardBuilder::~BoardBuilder() {}
