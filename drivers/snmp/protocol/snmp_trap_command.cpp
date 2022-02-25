#include "snmp_trap_command.h"

#include <iostream>
SnmpTrapCommand::SnmpTrapCommand(std::string version, std::string community, int maxOid, std::string ip, std::string port) {
  // request_ = std::make_shared<SnmpRequestPacket>(version, community, ip, port);
  // response_ = std::make_shared<SnmpResponsePacket>();
}

bool SnmpTrapCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string oid) {
  // spots_.push_back(spot);
  spotMap_[oid] = spot;
  return true;
}

std::shared_ptr<ICommand> SnmpTrapCommand::Clone(std::variant<int64_t, double, std::string> &args) { return nullptr; }

bool SnmpTrapCommand::IsTrap() { return true; }
