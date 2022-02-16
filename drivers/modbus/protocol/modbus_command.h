#pragma once

#include <command.h>

#include <string>

#include "modbus_packet.h"

class ModbusCommand : public Command {
 public:
  ModbusCommand(ModbusMode mode, const std::string &protocol, int addr, int code, int regBegin,
                int regNum);                                                   //手动构建的命令
  ModbusCommand(const std::string &protocol, int maxReg, int addr, int code);  //自动构建的命令
  bool TryPushSpot(std::shared_ptr<Spot> spot, uint code, uint regBegin, uint regEnd);

 private:
  bool manual_ = false;  //手动构建 还是自动构建
  int maxReg_;
};