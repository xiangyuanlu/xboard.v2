


class BoardBuilder
{
public:
    shard_ptr<Board> Build(shard_ptr<BoardInfo> boardInfo) {
        shard_ptr<Board> board;
        board->board_info_ = boardInfo;


        //判断是否模板设备，如果是模板设备
        shard_ptr<BoardTemplate> t;
        LoadManager::Load(boardInfo->board_type, boardInfo->is_template_board, t);
        builder_->BuildSpotsCommands(t, board);

        //非模板设备，TODO 
        return board;
    };

    void SetSpotsCommandsBuilder(shard_ptr<ISpotsCommandsBuilder> builder);

    shard_ptr<ISpotsCommandsBuilder> builder_;
}

