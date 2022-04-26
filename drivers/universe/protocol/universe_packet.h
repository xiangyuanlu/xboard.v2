#pragma once

#include <command.h>

#include <string>

#include "check/check.h"
#include "packet.h"

class UniversePacket : public PacketBase {
 public:
  int pack() override;
  int unpack() override;
};
