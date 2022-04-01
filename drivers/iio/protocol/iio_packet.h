#pragma once

#include <string>

#include "check/check.h"
#include "command.h"
#include "packet.h"
using namespace drivers::check;

class IIOPacket : public PacketBase {
  friend class IIOCommand;

 public:
  IIOPacket();  //读取指令

  int pack() override;
  int unpack() override;
};
