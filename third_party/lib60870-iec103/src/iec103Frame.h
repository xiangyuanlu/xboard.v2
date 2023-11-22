#pragma once
#include <iostream>
#include <memory>
#include <vector>
#ifndef DBG_NEW
#define DBG_NEW new
#endif
#ifndef PLACEMENT_NEW
#define PLACEMENT_NEW new
#endif

#define TRACEENDL(x) OutputDebugStringA(x)

class Frame {
 public:
  Frame() : Control(0x00), Address(0), CheckSum(0) {}
  /*Creates a dataunit. */
  Frame(uint8_t Ctrl, uint8_t Addr) : Control(Ctrl), Address(Addr), CheckSum(0) {}

  /*Computes the current frame size*/
  virtual size_t FrameSize() = 0;
  virtual int8_t ComputeChecksum() = 0;

  /*Creates a Control Byte for FT12*/
  static uint8_t CreateControlByte(const uint8_t PRM, const uint8_t FCB,
                                   const uint8_t FCV, const uint8_t F1, const uint8_t F2,
                                   const uint8_t F3, const uint8_t F4);

  /*Sets user data pointer for current frame*/
  //   void SetUserData(const void *pData, const size_t Size) {
  //     UserData = const_cast<void *>(pData);
  //     UserDataSize = Size;
  //   }

  /*Gets user data pointer for current frame*/
  //   void GetUserData(const void **pData, size_t *pSize) const {
  //     *pData = this->UserData;
  //     *pSize = this->UserDataSize;
  //   }

  /*Creates a raw buffer that can be send from a Communication Port*/
  virtual void *CreateRawBuffer(void *pData, size_t *pSize) const = 0;

  static const uint8_t Start = 0x10; /*Fixed field from 870-5-1*/
  uint8_t Control;                   //控制域
  uint8_t Address;                   //地址
  uint8_t CheckSum;                  //偶校验和
  static const uint8_t End = 0x16;   /*Fixed field from 870-5-1	 */
};
