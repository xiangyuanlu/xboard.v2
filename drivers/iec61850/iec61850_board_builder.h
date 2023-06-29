
#pragma once
#include "config/collect_config.h"
#include "iec61850_board.h"
#include "iec61850_command_builder.h"
#include "spots_commands_builder.h"
#include "template_manager.h"
class IEC61850BoardBuilder {
 private:
  IEC61850BoardBuilder(){};
  ~IEC61850BoardBuilder(){};

  IEC61850BoardBuilder(const IEC61850BoardBuilder &) = delete;
  IEC61850BoardBuilder &operator=(const IEC61850BoardBuilder &) = delete;

 public:
  static IEC61850BoardBuilder &Instance() {
    static IEC61850BoardBuilder builder_;
    return builder_;
  }

  std::shared_ptr<Board> Build(BoardInfo &info) {
    std::shared_ptr<Board> board = std::make_shared<IEC61850Board>();
    board->board_info_ = std::make_shared<BoardInfo>(info);

    board->status_.UpdateParam(info.interrupt_rule_param);
    std::string break_off_value;
    if (CollectConfig::Instance().ConfigGet("break_off_value", break_off_value) == 0 && !break_off_value.empty()) {
      board->break_off_value_ = break_off_value;
      /* code */
    }

    //判断是否模板设备，如果是模板设备
    std::shared_ptr<BoardTemplate> t =
        TemplateManager::Instance().GetTemplate(info.board_type);
    if (t == nullptr) return nullptr;
    auto builder_ = std::make_shared<IEC61850CommandBuilder>();
    if (builder_->BuildSpotsCommands(t, board) < 0) return nullptr;

    return board;
  }
};
