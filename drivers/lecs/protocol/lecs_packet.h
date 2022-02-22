
#pragma once

#include <string>

#include "check/check.h"
#include "packet.h"

enum LecsMode {
  kLecsRead = 0,
  kLecsWrite,
};

class LecsRequestPacket : public PacketBase {
  friend class LecsCommand;

 public:
  LecsRequestPacket(LecsMode mode, int addr, int ver, int cid1, int cid2);
  int pack() override;
  int unpack() override;

 public:
  LecsMode mode_;
  int ver_;
  int addr_;
  int cid1_;
  int cid2_;
};

class LecsResponcePacket : public PacketBase {
 public:
  int pack() override;
  int unpack() override;
};
