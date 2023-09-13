#pragma once
#include "board.h"
#include "iec104_board.h"
#include "pkg/util/log/log.h"
// #include "protocol/iec61850_command.h"
#include "spots_commands_builder.h"

class IEC104Spot : public Spot {
 public:
  int ioa;
  TypeID type;
};

class IEC104CommandBuilder : public ISpotsCommandsBuilder {
 public:
  IEC104CommandBuilder();
  ~IEC104CommandBuilder();
  int BuildSpotsCommands(std::shared_ptr<BoardTemplate> templateinfo,
                         std::shared_ptr<Board> board) override;
  bool buildBoardBaseInfo(std::shared_ptr<BoardTemplate> board_template,
                          std::shared_ptr<Board> board);

  std::unordered_map<std::string, TypeID> iec104TyMap;
};