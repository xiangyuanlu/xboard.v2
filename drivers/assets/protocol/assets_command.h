#pragma once

#include <command.h>

#include <string>

#include "assets_packet.h"

class AssetsCommand : public Command {
  public:
  AssetsCommand(CommandType mode, const std::string &cmdName, int addr, int code, int regBegin,
                int regNum);                                                   //手动构建的命令
  AssetsCommand(const std::string &protocol, int maxReg, int addr, int code);  //自动构建的命令
  bool TryPushSpot(std::shared_ptr<Spot> spot, uint code, uint regBegin, uint regEnd);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

  int DO(int sts) override;
  int SetULen(int uLen);

  private:
  std::string cmdName_;       //命令名称
  uint64_t execNum_ = 0;      //命令执行次数
  bool detectedCmd_ = false;  //此命令是不是检测命令
  int uBeginIdx_ = -1;        // U位起始
  int uEndIdx_ = -1;          // U位结束
  int period_ = -1;           //周期查询
  bool manual_ = false;       //手动构建 还是自动构建
  int maxReg_;
  int uLen_ = 1;  //设置u高参数
};