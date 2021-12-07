class ModbusSpotsCommands : public ISpotsCommandsBuilder
{
    int BuildSpotsCommands(shard_ptr<BoardTemplate> t ,shard_ptr<Board> board) override; 
}