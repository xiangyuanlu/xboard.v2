
#pragma once

#include <check.h>
#include <codec_manager.h>

#include <string>

#include "check/check.h"
#include "packet.h"
using namespace drivers::check;
using namespace drivers::codec;

enum LecsMode {
  kLecsRead = 0,
  kLecsWrite,
};

class LecsRequestPacket : public PacketBase {
  friend class LecsCommand;

 public:
  LecsRequestPacket(LecsMode mode, int addr, int ver, int cid1, int cid2, std::string cmdInfo);
  int pack() override;
  int unpack() override;

 private:
  LecsMode mode_;
  int ver_;
  int addr_;
  int cid1_;
  int cid2_;
  std::string cmdInfo_;
  std::string args;  //写指令的参数
  CheckFunc check_ = nullptr;
  EncodeFunc encode_ = nullptr;
};

class LecsResponcePacket : public PacketBase {
 public:
  int pack() override;
  int unpack() override;
};
