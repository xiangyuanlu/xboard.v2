#pragma once

#include <stdint.h>

#include <vector>

class PacketBase {
 public:
  std::vector<uint8_t> buf;  // TODO buf类

  bool is_variable_len;

  virtual int pack();
  virtual int unpack();
};