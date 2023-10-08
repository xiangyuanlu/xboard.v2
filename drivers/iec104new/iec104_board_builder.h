
#pragma once
#include "config/collect_config.h"
#include "iec104_board.h"
#include "iec104_command_builder.h"
#include "spots_commands_builder.h"
#include "template_manager.h"
class IEC104BoardBuilder {
 private:
  IEC104BoardBuilder(){};
  ~IEC104BoardBuilder(){};

  IEC104BoardBuilder(const IEC104BoardBuilder &) = delete;
  IEC104BoardBuilder &operator=(const IEC104BoardBuilder &) = delete;

 public:
  static IEC104BoardBuilder &Instance() {
    static IEC104BoardBuilder builder_;
    return builder_;
  }

  std::shared_ptr<Board> Build(BoardInfo &info) {
    std::shared_ptr<Board> board = std::make_shared<IEC104Board>();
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
    auto builder_ = std::make_shared<IEC104CommandBuilder>();
    if (builder_->BuildSpotsCommands(t, board) < 0) return nullptr;

    return board;
  }
};
