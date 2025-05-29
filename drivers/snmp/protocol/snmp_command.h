#pragma once
#include <command.h>

#include <string>

#include "snmp_packet.h"
#include <regex>
#include <vector>

class SnmpCommand : public Command {
  public:
  //手动构建的命令
  SnmpCommand(CommandType mode, std::string version, std::string community, int maxOid, std::string ip, std::string port, bool trap = false);
  SnmpCommand(CommandType mode, std::string version, std::string community, int maxOid, std::string ip, std::string port, SnmpValueType v_t);
  bool TryPushSpot(std::shared_ptr<Spot> spot, std::string oid, bool is_regex = false);

  std::shared_ptr<ICommand> Clone(std::variant<int64_t, double, std::string> &args) override;

  // oid -> spot
  std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;
  bool is_trap_;
  // static const std::regex oid_regex;
  std::unordered_map<std::string ,std::vector<std::shared_ptr<Spot>>> spotsRegex_;
  private:
  int maxOid_;
};
