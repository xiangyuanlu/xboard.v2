#pragma once
#include "board.h"
#include "iec61850_board.h"
#include "pkg/util/log/log.h"
#include "protocol/iec61850_command.h"
#include "spots_commands_builder.h"
class IEC61850CommandBuilder : public ISpotsCommandsBuilder {
 public:
  IEC61850CommandBuilder();
  virtual ~IEC61850CommandBuilder();
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                         std::shared_ptr<Board> board) override;
  bool loadDA(int num, std::shared_ptr<BoardTemplate> templateinfo, std::shared_ptr<Board> board, std::shared_ptr<IEC61850Board> iec61850_board);
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template,
                          std::shared_ptr<Board> board);

 private:
  ValueType getValueTypeFromStr(const std::string& valueType);
  eFunctionalConstraint getReadSpotFC(const std::string& fcStr);
  std::unordered_map<std::string, ValueType> typeMap;
  std::unordered_map<std::string_view, eFunctionalConstraint> readSpotFCMap;  //读测点的功能约束对应枚举
};