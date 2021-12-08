#include "modbus_spots_commands_builder.h"
// TODO 名称统一----------
int ModbusSpotsCommands::BuildSpotsCommands(std::shared_ptr<BoardTemplate> t,
                                            std::shared_ptr<Board> board) {
  // 读取基本信息，根据 协议名称使用不同的构建方式，构建测点和命令
  // 包括长度计算和便宜，以及组包解包方式
}