
#pragma once

#include <string>
#include <list>
#include "check/check.h"
#include "packet.h"

class SnmpRequestPacket : public PacketBase {
  friend class SnmpCommand;

  public:
  SnmpRequestPacket(std::string version, std::string community);
  int pack() override;
  int unpack() override;

  private:
  std::string ver_;
  std::string comm_;
  std::list<std::string> oidList_;
  // std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;
};

class SnmpResponsePacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
