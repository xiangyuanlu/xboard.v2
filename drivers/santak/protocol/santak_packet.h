#pragma once

#include <string>

#include "check/check.h"
#include "packet.h"

class SantakRequestPacket : public PacketBase {
  friend class SantakCommand;

 public:
  SantakRequestPacket(PacketMode mode);
  int pack() override;
  int unpack() override;

 public:
  PacketMode mode_;
  std::string cmdId_;
};

class SantakResponcePacket : public PacketBase {
 public:
  int pack() override;
  int unpack() override;
};
