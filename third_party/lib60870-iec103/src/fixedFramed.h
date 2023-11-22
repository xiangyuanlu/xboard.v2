#pragma once
#include <memory>
#include <vector>

#include "iec103Frame.h"

class FixedFramed : public Frame {
 public:
  FixedFramed() : Frame(){};
  FixedFramed(uint8_t ctrlField, uint8_t addr) : Frame(ctrlField, addr){};
  FixedFramed(const std::vector<uint8_t>& data, size_t dataSize);
  size_t FrameSize() ~FixedFramed();
};
