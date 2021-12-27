#pragma once

#include <stdint.h>

#include <vector>

class PacketBase
{
public:
  std::vector<uint8_t> buf; // TODO buf类

  bool is_variable_len;

  PacketBase(){};
  virtual ~PacketBase(){};
  virtual int pack() = 0;
  virtual int unpack() = 0;
};