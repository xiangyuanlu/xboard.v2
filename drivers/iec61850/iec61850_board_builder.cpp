// #include "iec61850_board_builder.h"

// #include "iec61850_board.h"
// #include "template_manager.h"

// std::shared_ptr<Board> IEC61850BoardBuilder::Build(BoardInfo &info) {
//   std::shared_ptr<Board> board = std::make_shared<IEC61850Board>();
//   board->board_info_ = std::make_shared<BoardInfo>(info);

//   board->status_.UpdateParam(info.interrupt_rule_param);

//   //判断是否模板设备，如果是模板设备
//   std::shared_ptr<BoardTemplate> t =
//   TemplateManager::Instance().GetTemplate(info.board_type);
//   // builder_->BuildSpotsCommands(t, board);

//   return board;
// };

// void IEC61850BoardBuilder::SetSpotsCommandsBuilder(
//     std::shared_ptr<ISpotsCommandsBuilder> builder){
//     // builder_ = builder;
// };

// template <typename cmdBuilder>
// std::shared_ptr<Board> IEC61850BoardBuilder::Build(BoardInfo &info) {
//   std::shared_ptr<Board> board = std::make_shared<IEC61850Board>();
//   board->board_info_ = std::make_shared<BoardInfo>(info);

//   board->status_.UpdateParam(info.interrupt_rule_param);

//   //判断是否模板设备，如果是模板设备
//   std::shared_ptr<BoardTemplate> t =
//       TemplateManager::Instance().GetTemplate(info.board_type);
//   if (t == nullptr) return nullptr;
//   auto builder_ = std::make_shared<cmdBuilder>();
//   if (builder_->BuildSpotsCommands(t, board) < 0) return nullptr;

//   return board;
// }