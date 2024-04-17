#pragma once

#include <command.h>

#include <string>

#include "check/check.h"
#include "packet.h"
class SantakRequestPacket : public PacketBase {
  friend class SantakCommand;

 public:
  SantakRequestPacket(CommandType mode, const std::string& cmdId);
  int pack() override;
  int unpack() override;

 public:
  CommandType mode_;
  std::string cmdId_;
};

class SantakResponcePacket : public PacketBase {
 public:
  SantakResponcePacket(const std::string& header, const std::string& body,
                       const std::string& tail);
  int pack() override;
  int unpack() override;

 public:
  std::string header_;
  std::string body_;
  std::string tail_;
};
