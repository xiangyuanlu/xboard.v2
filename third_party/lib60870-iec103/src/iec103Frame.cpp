#include "iec103Frame.h"

Frame::Frame() : Control(0x00), Address(0), CheckSum(0) {
}

uint8_t Frame::CreateControlByte(const uint8_t PRM, const uint8_t FCB,
                                 const uint8_t FCV, const uint8_t F1, const uint8_t F2,
                                 const uint8_t F3, const uint8_t F4) {
  uint8_t ret = 0;

  if (PRM != 0) ret |= 0x40;
  if (FCB != 0) ret |= 0x20;
  if (FCV != 0) ret |= 0x10;
  if (F1 != 0) ret |= 0x8;
  if (F2 != 0) ret |= 0x4;
  if (F3 != 0) ret |= 0x2;
  if (F4 != 0) ret |= 0x1;
  return ret;
}