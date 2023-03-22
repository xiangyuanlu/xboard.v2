#pragma once

#include <stdint.h>

#include <chrono>
#include <vector>

enum PacketMode
{
  kPacketRead = 0,
  kPacketWrite,
};

class PacketBase {
  public:
  std::vector<uint8_t> buf;
  std::string errMsg_;
  decltype(std::chrono::system_clock::now()) timestamp;

  bool is_variable_len;

  PacketBase(){};
  virtual ~PacketBase(){};
  virtual int pack() = 0;
  // //// int >0 pakage is ready, if 0 not ready if <0
  // virtual int PushData(char *buffer, int size);
  virtual int unpack() = 0;
};