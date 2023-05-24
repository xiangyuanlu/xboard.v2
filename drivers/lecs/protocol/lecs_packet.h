
#pragma once

#include <check.h>
#include <codec_manager.h>
#include <command.h>

#include <string>

#include "check/check.h"
#include "packet.h"
using namespace drivers::check;
using namespace drivers::codec;

class LecsRequestPacket : public PacketBase {
  friend class LecsCommand;

  public:
  LecsRequestPacket(CommandType mode, int addr, int ver, int cid1, int cid2, int size, std::string cmdInfo);
  int pack() override;
  int unpack() override;

  private:
  CommandType mode_;
  int ver_;
  int addr_;
  int cid1_;
  int cid2_;
  int size_;
  std::string cmdInfo_;
  std::string args;  //写指令的参数
  CheckFunc check_ = nullptr;
};

class LecsResponsePacket : public PacketBase {
  friend class LecsCommand;

 public:
  int pack() override;
  int unpack() override;
  LecsResponsePacket(int addr, int ver);

 private:
  int ver_;
  int addr_;
  int totalLen_ = 18;  //数据段之前的固定字段长度加上校验和结尾
};

inline static void LecsLen(const int& length, uint8_t* buf);

static int translate(uint8_t num);