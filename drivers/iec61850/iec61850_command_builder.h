#pragma once
#include "board.h"
#include "iec61850_board.h"
#include "pkg/util/log/log.h"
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
  std::unordered_map<std::string, unsigned int> typeMap;
};