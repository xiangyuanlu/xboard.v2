#include "104frame.h"
const int apduMaxSize = 255;

IEC104frame::IEC104frame(/* args */) {
  apdu.resize(255, 0);
  apdu[0] = 0x68;
  bufSize = 6;
}

IEC104frame::~IEC104frame() {}

void IEC104frame::init(const CS101_AppLayerParameters& protocolParam, TypeID typeId, int vsq, CS101_CauseOfTransmission cot, int ca) {
  //设置数据类型
  setNextByte(typeId);
  //可变结构限定词
  setNextByte((uint8_t)vsq);

  /* encode COT 错误原因 */
  setNextByte((uint8_t)cot);
  if (protocolParam.sizeOfCOT == 2) {
    setNextByte((uint32_t)protocolParam.originatorAddress);
  }

  /* encode CA 公共地址*/
  setNextByte((uint8_t)(ca & 0xff));
  if (protocolParam.sizeOfCA == 2)
    setNextByte((uint8_t)((ca & 0xff00) >> 8));
}

int IEC104frame::getbufSize() {
  return bufSize;
}

bool IEC104frame::setNextByte(uint8_t byte) {
  if (bufSize > 254)
    return false;
  apdu[bufSize] = byte;
  bufSize++;
  return true;
}

bool IEC104frame::appendBytes(uint8_t* bytes, int byteSize) {
  if (bufSize + byteSize > 254)
    return false;
  apdu.insert(apdu.begin() + bufSize, bytes, bytes + byteSize);
  bufSize += byteSize;
  return true;
}

bool IEC104frame::setElement(int pos, uint8_t byte) {
  if (pos > bufSize || pos < 0)
    return false;
  apdu[pos] = byte;
  return true;
}

bool IEC104frame::addIOA(const CS101_AppLayerParameters& protocolParam, int ioa) {
  setNextByte((uint8_t)(ioa & 0xff));
  if (protocolParam.sizeOfIOA > 1) {
    if (!setNextByte((uint8_t)((ioa / 0x100) & 0xff)))
      return false;
  }
  if (protocolParam.sizeOfIOA > 2) {
    if (!setNextByte((uint8_t)((ioa / 0x10000) & 0xff)))
      return false;
  }
  return true;
}

std::vector<uint8_t> IEC104frame::getBuffer() {
  std::vector<uint8_t> subBuf(apdu.begin(), apdu.begin() + bufSize);
  return subBuf;
}

int IEC104frame::getSpaceLeft() {
  return apduMaxSize - bufSize;
}