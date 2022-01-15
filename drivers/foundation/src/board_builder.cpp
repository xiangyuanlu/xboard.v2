#include "board_builder.h"

using namespace std;
std::shared_ptr<Board> BoardBuilder::Build(BoardInfo &info)
{
    std::shared_ptr<Board> board = std::make_shared<Board>();
    board->board_info_ = make_shared<BoardInfo>(info);

    //判断是否模板设备，如果是模板设备
    std::shared_ptr<BoardTemplate> t = std::make_shared<BoardTemplate>();
    int ret = LoadManager::Load(info.board_type, info.is_template_board, t);
    builder_->BuildSpotsCommands(t, board);

    return board;
};

void BoardBuilder::SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder)
{
    builder_ = builder;
};