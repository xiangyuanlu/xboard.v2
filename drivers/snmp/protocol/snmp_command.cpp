#include "snmp_command.h"

#include <iostream>
SnmpCommand::SnmpCommand(std::string version, std::string community, int maxOid, std::string ip, std::string port, bool trap) {
  request_ = std::make_shared<SnmpRequestPacket>(version, community, ip, port);
  response_ = std::make_shared<SnmpResponsePacket>();
  is_trap_ = trap;
}

bool SnmpCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string oid) {
  if (false == is_trap_ && spots_.size() >= maxOid_) return false;
  auto req = std::dynamic_pointer_cast<SnmpRequestPacket>(request_);
  req->oidList_.push_back(oid);
  spots_.push_back(spot);
  spotMap_[oid] = spot;
  return true;
}

std::shared_ptr<ICommand> SnmpCommand::Clone(std::variant<int64_t, double, std::string> &args) { return nullptr; }
