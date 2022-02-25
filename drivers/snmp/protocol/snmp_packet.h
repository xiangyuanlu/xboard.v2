
#pragma once

#include <list>
#include <string>

#include "check/check.h"
#include "packet.h"

class SnmpRequestPacket : public PacketBase {
  friend class SnmpCommand;

  public:
  SnmpRequestPacket(std::string version, std::string community, std::string ip, std::string port);
  int pack() override;
  int unpack() override;

  private:
  std::string ver_;
  std::string comm_;
  std::list<std::string> oidList_;
  long req_id;
  uint32_t dst_ip;
  int dst_port;
  // std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;
};

class SnmpResponsePacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
