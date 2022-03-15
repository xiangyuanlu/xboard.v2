

#pragma once

#include <command.h>

#include <string>
#include <tuple>
#include <vector>

enum IIOMode {
  kIIORead = 0,
  kIIOWrite,
};

enum IIOType {

  kIIORBC02 = 0,  //彩绘C02 一般用于AU02
  kIIORBA02,      //彩虹A02 一般用于资产条网关
  kIIOXBM,        //电池网关
  kIIORBC,        //彩虹C
  kIIORBCRJ45,    //彩绘C-RJ45
  kIIORBB,        //彩虹B
  kIIORBA,        //彩绘A
  kIIOLightingA,  //雷电A
  kIIOLightingB,
  kIIORBC02Obsolete,  // ucLic版本的C02 ，不在支持
};

class IIOCommand : public Command {
  friend class IIOCommandExecutor;

 public:
  IIOCommand(std::string protocol, CommandType mode);
  bool TryPushSpot(std::shared_ptr<Spot> spot, std::string arg1, std::string arg2, std::string arg3, std::string arg4);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

 private:
  std::string protocol_;  //对应的协议名称
  CommandType mode_;
  IIOType type_;
  //对应点表中的 [测点id] [字段1]，[字段2]，[字段3]，[字段4]
  std::vector<std::tuple<int, std::string, std::string, std::string, std::string>> iioParams_;
};