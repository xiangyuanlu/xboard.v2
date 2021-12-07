class ISpotsCommandsBuilder
{
    virtual int BuildSpotsCommands(shard_ptr<BoardTemplate> t ,shard_ptr<Board> board);
}

class SpotBuilderHelper {
    static int BuildSpot(row, Spot); // 构建测点基本信息，解析函数，转换函数，以及测点解析所需参数
}