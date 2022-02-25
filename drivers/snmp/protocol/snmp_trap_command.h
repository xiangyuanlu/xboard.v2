#pragma once
#include <command.h>

#include <string>

#include "snmp_packet.h"

class SnmpTrapCommand : public Command {
  public:
  //手动构建的命令
  SnmpTrapCommand(std::string version, std::string community, int maxOid, std::string ip, std::string port);
  bool TryPushSpot(std::shared_ptr<Spot> spot, std::string oid);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

  // oid -> spot
  std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;

  virtual bool IsTrap();

  private:
  int maxOid_;
};