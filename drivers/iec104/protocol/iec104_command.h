#pragma once
#include <command.h>

#include <string>

class Iec104Command : public Command {
 public:
  //手动构建的命令
  Iec104Command(CommandType mode);
  bool TryPushSpot(std::shared_ptr<Spot> spot);

  std::shared_ptr<ICommand> Clone(
      std::variant<int64_t, double, std::string> &args) override;

  /*// cmdinfo -> spot 这里是测点map吗
  std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;

  RequestType request_type_;
  //下一次执行时间
  uint32_t nextExecTime_;
  uint32_t addr_;
  uint32_t infoACK_;
  uint32_t noResponseReconnect;  //连续无返回次数后重联*/
};