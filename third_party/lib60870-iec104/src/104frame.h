#pragma once

#include <memory>
#include <vector>

#include "iec60870_common.h"
class IEC104frame {
 private:
  std::vector<uint8_t> apdu;  //最大值255
  int bufSize;

 public:
  IEC104frame(/* args */);
  ~IEC104frame();
  void init(const CS101_AppLayerParameters& protocolParam, TypeID typeId, int vsq, CS101_CauseOfTransmission cot, int ca);
  int getbufSize();
  bool setNextByte(uint8_t byte);                                       //追加单字节
  bool appendBytes(uint8_t* bytes, int byteSize);                       //追加多字节（复杂的数据类型）
  bool setElement(int pos, uint8_t byte);                               //修改
  bool addIOA(const CS101_AppLayerParameters& protocolParam, int ioa);  //增加数据地址
  std::vector<uint8_t> getBuffer();
  int getSpaceLeft();
};
