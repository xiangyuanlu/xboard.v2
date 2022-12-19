#include "board_builder.h"

#include "template_manager.h"
using namespace std;
std::shared_ptr<Board> BoardBuilder::Build(BoardInfo &info) {
  std::shared_ptr<Board> board = std::make_shared<Board>();
  board->board_info_ = make_shared<BoardInfo>(info);

  board->status_.UpdateParam(info.interrupt_rule_param);

  //判断是否模板设备，如果是模板设备
  std::shared_ptr<BoardTemplate> t = TemplateManager::Instance().GetTemplate(info.board_type);
  if (t == nullptr) return nullptr;

  if (builder_->BuildSpotsCommands(t, board) < 0) return nullptr;

  return board;
};

void BoardBuilder::SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) { builder_ = builder; };