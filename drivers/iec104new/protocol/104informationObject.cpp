#include "104informationObject.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <chrono>
#include <iostream>
#include <memory>
#include <vector>

#include "104frame.h"
#include "iec60870_common.h"

int getScaledValue(const std::vector<uint8_t>& encode) {
  int value;
  value = encode[0];
  value += (encode[1] * 0x100);
  if (value > 32767)
    value = value - 65536;
  return value;
}

void setScaledValue(std::vector<uint8_t>& encode, int value) {
  encode.resize(2);
  int valueToEncode;
  if (value < 0)
    valueToEncode = value + 65536;
  else
    valueToEncode = value;
  encode[0] = (uint8_t)(valueToEncode % 256);
  encode[1] = (uint8_t)(valueToEncode / 256);
}

uint64_t CP56Time2aToMsTimestamp(const std::vector<uint8_t>& cp56time2a) {
  struct tm tmTime;
  tmTime.tm_sec = (cp56time2a[0] + (cp56time2a[1] * 0x100)) / 1000;
  tmTime.tm_min = (cp56time2a[2] & 0x3f);
  tmTime.tm_hour = (cp56time2a[3] & 0x1f);
  tmTime.tm_mday = (cp56time2a[4] & 0x1f);
  tmTime.tm_mon = (cp56time2a[5] & 0x0f) - 1;
  tmTime.tm_year = (cp56time2a[6] & 0x7f) + 100;

  time_t timestamp = mktime(&tmTime);
  uint64_t timestampMs = (uint64_t)(timestamp * 1000) + (cp56time2a[0] + (cp56time2a[1] * 0x100)) % 1000;
  return timestampMs;
}

void setCP56Time2aFromMsTimestamp(std::vector<uint8_t>& self, uint64_t timestamp) {
  self.resize(7, 0);
  time_t timeval = timestamp / 1000;
  int msPart = timestamp % 1000;
  struct tm tmTime;
  gmtime_r(&timeval, &tmTime);

  // setMillisecond
  int millies = self[0] + (self[1] * 0x100);
  millies = millies - (millies % 1000);
  millies = millies + msPart;
  self[0] = (uint8_t)(millies & 0xff);
  self[1] = (uint8_t)((millies / 0x100) & 0xff);

  // set second
  millies = self[0] + (self[1] * 0x100);
  int msvalue = millies % 1000;
  millies = (tmTime.tm_sec * 1000) + msvalue;
  self[0] = (uint8_t)(millies & 0xff);
  self[1] = (uint8_t)((millies / 0x100) & 0xff);

  // set minute
  self[2] = (uint8_t)((self[2] & 0xc0) | (tmTime.tm_min & 0x3f));

  // set hour
  self[3] = (uint8_t)((self[3] & 0xe0) | (tmTime.tm_hour & 0x1f));

  // set DayofMonth
  self[4] = (uint8_t)((self[4] & 0xe0) + (tmTime.tm_mday & 0x1f));

  // set day of week 0=no present
  self[4] = (uint8_t)((self[4] & 0x1f) | ((0 & 0x07) << 5));

  // set mouth
  self[5] = (uint8_t)((self[5] & 0xf0) + ((tmTime.tm_mon + 1) & 0x0f));

  // set year
  int yearValue = tmTime.tm_year % 100;
  self[6] = (uint8_t)((self[6] & 0x80) + (yearValue & 0x7f));
}

int64_t getTimestampMs() {
  auto tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
      std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

int64_t InformationObject::getTimestampOfIO() {
  return getTimestampMs();
}

void InformationObject::getAddrFromBuff(const CS101_AppLayerParameters& param, const std::vector<uint8_t>& msg, int startIndex) {
  int ioa = msg[startIndex];
  if (param.sizeOfIOA > 1)
    ioa += (msg[startIndex + 1] * 0x100);
  if (param.sizeOfIOA > 2)
    ioa += (msg[startIndex + 2] * 0x10000);
  this->addr = ioa;
}

void InformationObject::encodeBase(IEC104frame& frame, const CS101_AppLayerParameters& param, bool isSequence) {
  if (!isSequence) {
    frame.setNextByte((uint8_t)(this->addr & 0xff));
    if (param.sizeOfIOA > 1)
      frame.setNextByte((uint8_t)((this->addr / 0x100) & 0xff));
    if (param.sizeOfIOA > 2)
      frame.setNextByte((uint8_t)((this->addr / 0x10000) & 0xff));
  }
}

bool InformationObject::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  return false;
}

SinglePoint::SinglePoint(int ioa, bool value, QualityDescriptor quality) {
  addr = ioa;
  this->value = value;
  this->quality = quality;
  this->type = M_SP_NA_1;
}

std::shared_ptr<SinglePoint> SinglePoint::creatSinglePoint(const CS101_AppLayerParameters& appLayer,
                                                           const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  //检查剩余长度
  int minSize = startIndex + 1;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto singlePoint = std::make_shared<SinglePoint>();
  singlePoint->type = M_SP_NA_1;
  //非连续可以直接获取数据地址
  if (!isSequence) {
    singlePoint->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  uint8_t quality = msg[startIndex];
  singlePoint->value = ((quality & 0x01) == 0x01);
  singlePoint->quality = (QualityDescriptor)(quality & 0xf0);
  return singlePoint;
}

std::variant<int64_t, double, std::string> SinglePoint::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

void SinglePoint::setValue(int value) {
  this->value = value;
}

uint8_t SinglePoint::getQuality() {
  return quality;
}

SinglePointWithCP56Time2a::SinglePointWithCP56Time2a(int ioa, bool value, QualityDescriptor quality, const std::vector<uint8_t> cp56Time2a) {
  addr = ioa;
  this->value = value;
  this->quality = quality;
  this->type = M_SP_TB_1;
  timestamp = cp56Time2a;
}

std::variant<int64_t, double, std::string> SinglePointWithCP56Time2a::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t SinglePointWithCP56Time2a::getQuality() {
  return quality;
}

int64_t SinglePointWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

DoublePoint::DoublePoint(int ioa, DoublePointValue doubleValue, QualityDescriptor quality) {
  addr = ioa;
  this->value = doubleValue;
  this->quality = quality;
  this->type = M_DP_NA_1;
}

std::variant<int64_t, double, std::string> DoublePoint::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t DoublePoint::getQuality() {
  return quality;
}

void DoublePoint::setValue(int value) {
  this->value = (DoublePointValue)value;
}

std::shared_ptr<DoublePoint> DoublePoint::creatDoublePoint(const CS101_AppLayerParameters& appLayer,
                                                           const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 1;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<DoublePoint>();
  io->type = M_DP_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  uint8_t quality = msg[startIndex++];
  io->value = (DoublePointValue)(quality & 0x03);
  io->quality = (QualityDescriptor)(quality & 0xf0);
  return io;
}

std::shared_ptr<SinglePointWithCP56Time2a> SinglePointWithCP56Time2a::creatSinglePointWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                                     const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 8;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SinglePointWithCP56Time2a>();
  io->type = M_SP_TA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  uint8_t quality = msg[startIndex++];
  io->value = ((quality & 0x01) == 0x01);
  io->quality = (QualityDescriptor)(quality & 0xf0);

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];
  return io;
}

StepPositionInformation::StepPositionInformation(int ioa, int value, bool isTransient, QualityDescriptor quality) {
  addr = ioa;
  this->type = M_ST_NA_1;
  //步位置信息范围-64到63
  if (value > 63)
    value = 63;
  if (value < -64)
    value = -64;
  this->value = value;
  if (isTransient)
    this->value = value | 0x80;
  this->quality = quality;
}

std::variant<int64_t, double, std::string> StepPositionInformation::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t StepPositionInformation::getQuality() {
  return quality;
}

void StepPositionInformation::setValue(int value) {
  this->value = (uint8_t)value;
}

std::shared_ptr<StepPositionInformation> StepPositionInformation::creatStepPosition(const CS101_AppLayerParameters& appLayer,
                                                                                    const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 2;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<StepPositionInformation>();
  io->type = M_ST_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  io->value = msg[startIndex++];
  io->quality = (QualityDescriptor)msg[startIndex];

  return io;
}

BitString32::BitString32(int ioa, uint32_t value) {
  this->type = M_BO_NA_1;
  addr = ioa;
  this->value = value;
  this->quality = IEC60870_QUALITY_GOOD;
}

std::variant<int64_t, double, std::string> BitString32::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t BitString32::getQuality() {
  return quality;
}

void BitString32::setValue(uint32_t value) {
  this->value = value;
}

std::shared_ptr<BitString32> BitString32::creatBitString32(const CS101_AppLayerParameters& appLayer,
                                                           const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 5;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<BitString32>();
  io->type = M_BO_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  uint32_t value;
  value = msg[startIndex++];
  value += (uint32_t)(msg[startIndex++] * 0x100);
  value += (uint32_t)(msg[startIndex++] * 0x10000);
  value += (uint32_t)(msg[startIndex++] * 0x1000000);
  io->value = value;

  io->quality = (QualityDescriptor)msg[startIndex++];

  return io;
}

PackedSinglePointWithSCD::PackedSinglePointWithSCD(int ioa, const std::vector<uint8_t>& scd, QualityDescriptor quality) {
  this->type = M_PS_NA_1;
  addr = ioa;
  this->scd = scd;
  this->quality = quality;
}

std::variant<int64_t, double, std::string> PackedSinglePointWithSCD::getValue() {
  std::string resStr = "";
  for (int i = 0; i < 4; i++)
    resStr += std::to_string(scd[i]);
  return std::variant<int64_t, double, std::string>(resStr);
}

uint8_t PackedSinglePointWithSCD::getQuality() {
  return quality;
}

void PackedSinglePointWithSCD::setValue(const std::vector<uint8_t>& scd) {
  this->scd = scd;
}

std::shared_ptr<PackedSinglePointWithSCD> PackedSinglePointWithSCD::creatPackedSinglePointWithSCD(const CS101_AppLayerParameters& appLayer,
                                                                                                  const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 5;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<PackedSinglePointWithSCD>();
  io->type = M_PS_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->scd.resize(4);
  io->scd[0] = msg[startIndex++];
  io->scd[1] = msg[startIndex++];
  io->scd[2] = msg[startIndex++];
  io->scd[3] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex];

  return io;
}

DoublePointWithCP56Time2a::DoublePointWithCP56Time2a(int ioa, DoublePointValue doubleValue, QualityDescriptor quality, const std::vector<uint8_t>& timestamp) {
  this->type = M_DP_TB_1;
  this->addr = ioa;
  this->value = doubleValue;
  this->timestamp = timestamp;
  this->quality = quality;
}

std::variant<int64_t, double, std::string> DoublePointWithCP56Time2a::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)value);
}

uint8_t DoublePointWithCP56Time2a::getQuality() {
  return quality;
}

void DoublePointWithCP56Time2a::setValue(int value) {
  this->value = (DoublePointValue)value;
}

int64_t DoublePointWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<DoublePointWithCP56Time2a> DoublePointWithCP56Time2a::creatDoublePointWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                                     const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 8;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<DoublePointWithCP56Time2a>();
  io->type = M_DP_TB_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  uint quality = msg[startIndex++];
  io->value = (DoublePointValue)(quality & 0x03);
  io->quality = (QualityDescriptor)(quality & 0xf0);

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++) {
    io->timestamp[i] = msg[startIndex + i];
  }

  return io;
}

MeasuredValueNormailized::MeasuredValueNormailized(int ioa, float value, QualityDescriptor quality) {
  this->value.resize(2);
  this->type = M_ME_NA_1;
  this->addr = ioa;
  setFloatValue(value);
  this->quality = quality;
}

std::variant<int64_t, double, std::string> MeasuredValueNormailized::getValue() {
  float result = (float)(getScaledValue(this->value) / 32767.f);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t MeasuredValueNormailized::getQuality() {
  return quality;
}

void MeasuredValueNormailized::setFloatValue(float value) {
  //归一化值范围：-1～1
  if (value > 1.0f)
    value = 1.0f;
  else if (value < -1.0f)
    value = -1.0f;
  int scaledValue = (int)(value * 32767.f);
  setScaledValue(this->value, scaledValue);
}

std::shared_ptr<MeasuredValueNormailized> MeasuredValueNormailized::creatMeasuredValueNormailized(const CS101_AppLayerParameters& appLayer,
                                                                                                  const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 3;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueNormailized>();
  io->type = M_ME_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  return io;
}

MeasuredValueScaled::MeasuredValueScaled() {
}

MeasuredValueScaled::MeasuredValueScaled(int ioa, int value, QualityDescriptor quality) {
  this->value.resize(2);
  this->type = M_ME_NB_1;
  this->addr = ioa;
  setScaledValue(this->value, value);
  this->quality = quality;
}

std::variant<int64_t, double, std::string> MeasuredValueScaled::getValue() {
  int val = getScaledValue(value);
  return std::variant<int64_t, double, std::string>((int64_t)val);
}

uint8_t MeasuredValueScaled::getQuality() {
  return quality;
}

void MeasuredValueScaled::setValue(int value) {
  setScaledValue(this->value, value);
}

std::shared_ptr<MeasuredValueScaled> MeasuredValueScaled::creatMeasuredValueScaled(const CS101_AppLayerParameters& appLayer,
                                                                                   const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 3;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueScaled>();
  io->type = M_ME_NB_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  return io;
}

MeasuredValueShort::MeasuredValueShort(int ioa, float value, QualityDescriptor quality) {
  this->type = M_ME_NC_1;
  this->addr = ioa;
  this->value = value;
  this->quality = quality;
}

std::variant<int64_t, double, std::string> MeasuredValueShort::getValue() {
  return std::variant<int64_t, double, std::string>(value);
}

uint8_t MeasuredValueShort::getQuality() {
  return quality;
}

void MeasuredValueShort::setValue(float value) {
  this->value = value;
}

std::shared_ptr<MeasuredValueShort> MeasuredValueShort::creatMeasuredValueShort(const CS101_AppLayerParameters& appLayer,
                                                                                const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 5;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueShort>();
  io->type = M_ME_NC_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  uint8_t* valueBytes = (uint8_t*)&(io->value);
  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  return io;
}

MeasuredValueNormailizedWithoutQuality::MeasuredValueNormailizedWithoutQuality(int ioa, float value) {
  this->type = M_ME_ND_1;
  this->addr = ioa;
  setFloatValue(value);
}

std::variant<int64_t, double, std::string> MeasuredValueNormailizedWithoutQuality::getValue() {
  float result = (float)(getScaledValue(this->value) / 32767.f);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t MeasuredValueNormailizedWithoutQuality::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void MeasuredValueNormailizedWithoutQuality::setFloatValue(float value) {
  //归一化值范围：-1～1
  if (value > 1.0f)
    value = 1.0f;
  else if (value < -1.0f)
    value = -1.0f;
  int scaledValue = (int)((value * 32767.5f) - 0.5);
  setScaledValue(this->value, scaledValue);
}

std::shared_ptr<MeasuredValueNormailizedWithoutQuality> MeasuredValueNormailizedWithoutQuality::creatMeasuredValueNormailizedWithoutQuality(const CS101_AppLayerParameters& appLayer,
                                                                                                                                            const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 2;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueNormailizedWithoutQuality>();
  io->type = M_ME_ND_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  return io;
}

StepPositionWithCP56Time2a::StepPositionWithCP56Time2a(int ioa, int value, bool isTransient, QualityDescriptor quality, const std::vector<uint8_t>& timestamp) {
  addr = ioa;
  this->type = M_ST_TB_1;
  //步位置信息范围-64到63
  if (value > 63)
    value = 63;
  if (value < -64)
    value = -64;
  this->value = value;
  if (isTransient)
    this->value = value | 0x80;
  this->quality = quality;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> StepPositionWithCP56Time2a::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t StepPositionWithCP56Time2a::getQuality() {
  return quality;
}

void StepPositionWithCP56Time2a::setValue(int value) {
  this->value = (uint8_t)value;
}

int64_t StepPositionWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<StepPositionWithCP56Time2a> StepPositionWithCP56Time2a::creatStepPositionWithCP56Time2a(const CS101_AppLayerParameters& appLayer,
                                                                                                        const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 9;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<StepPositionWithCP56Time2a>();
  io->type = M_ST_TB_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  io->value = msg[startIndex++];
  io->quality = (QualityDescriptor)msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

BitString32WithCP56Time2a::BitString32WithCP56Time2a(int ioa, uint32_t value, const std::vector<uint8_t>& timestamp) {
  this->type = M_BO_TB_1;
  addr = ioa;
  this->value = value;
  this->quality = IEC60870_QUALITY_GOOD;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> BitString32WithCP56Time2a::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
  return result;
}

uint8_t BitString32WithCP56Time2a::getQuality() {
  return quality;
}

void BitString32WithCP56Time2a::setValue(int value) {
  this->value = (uint32_t)value;
}

int64_t BitString32WithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<BitString32WithCP56Time2a> BitString32WithCP56Time2a::creatBitString32WithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 12;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<BitString32WithCP56Time2a>();
  io->type = M_BO_TB_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  uint32_t value;
  value = msg[startIndex++];
  value += ((uint32_t)msg[startIndex++] * 0x100);
  value += ((uint32_t)msg[startIndex++] * 0x10000);
  value += ((uint32_t)msg[startIndex++] * 0x1000000);
  io->value = value;
  io->quality = (QualityDescriptor)msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

MeasuredValueNormailizedWithCP56Time2a::MeasuredValueNormailizedWithCP56Time2a(int ioa, float value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp) {
  this->value.resize(2);
  this->type = M_ME_TD_1;
  this->addr = ioa;
  setFloatValue(value);
  this->quality = quality;
}

std::variant<int64_t, double, std::string> MeasuredValueNormailizedWithCP56Time2a::getValue() {
  float result = (float)(getScaledValue(this->value) / 32767.f);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t MeasuredValueNormailizedWithCP56Time2a::getQuality() {
  return quality;
}

void MeasuredValueNormailizedWithCP56Time2a::setFloatValue(float value) {
  //归一化值范围：-1～1
  if (value > 1.0f)
    value = 1.0f;
  else if (value < -1.0f)
    value = -1.0f;
  int scaledValue = (int)(value * 32767.f);
  setScaledValue(this->value, scaledValue);
}

int64_t MeasuredValueNormailizedWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<MeasuredValueNormailizedWithCP56Time2a> MeasuredValueNormailizedWithCP56Time2a::creatMeasuredValueNormailizedWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 10;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueNormailizedWithCP56Time2a>();
  io->type = M_ME_TD_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

MeasuredValueScaledWithCP56Time2a::MeasuredValueScaledWithCP56Time2a(int ioa, int value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp) {
  this->value.resize(2);
  this->type = M_ME_TE_1;
  this->addr = ioa;
  setScaledValue(this->value, value);
  this->quality = quality;
}

std::variant<int64_t, double, std::string> MeasuredValueScaledWithCP56Time2a::getValue() {
  int64_t result = getScaledValue(this->value);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t MeasuredValueScaledWithCP56Time2a::getQuality() {
  return quality;
}

void MeasuredValueScaledWithCP56Time2a::setValue(int value) {
  setScaledValue(this->value, value);
}

int64_t MeasuredValueScaledWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<MeasuredValueScaledWithCP56Time2a> MeasuredValueScaledWithCP56Time2a::creatMeasuredValueScaledWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 10;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueScaledWithCP56Time2a>();
  io->type = M_ME_TE_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

MeasuredValueShortWithCP52Time2a::MeasuredValueShortWithCP52Time2a(int ioa, float value, QualityDescriptor quality, const std::vector<uint8_t>& timestamp) {
  this->type = M_ME_TF_1;
  this->addr = ioa;
  this->value = value;
  this->quality = quality;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> MeasuredValueShortWithCP52Time2a::getValue() {
  return std::variant<int64_t, double, std::string>(value);
}

uint8_t MeasuredValueShortWithCP52Time2a::getQuality() {
  return quality;
}

void MeasuredValueShortWithCP52Time2a::setValue(float value) {
  this->value = value;
}

int64_t MeasuredValueShortWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<MeasuredValueShortWithCP52Time2a> MeasuredValueShortWithCP52Time2a::creatMeasuredValueShortWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 12;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<MeasuredValueShortWithCP52Time2a>();
  io->type = M_ME_TF_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  uint8_t* valueBytes = (uint8_t*)&(io->value);
  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

  io->quality = (QualityDescriptor)msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

EventOfProtectionEquipmentWithCP52Time2a::EventOfProtectionEquipmentWithCP52Time2a(int ioa, uint8_t singleEvent, const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56) {
  this->type = M_EP_TD_1;
  this->addr = ioa;
  this->value = singleEvent;
  this->timestampCP16 = timecp16;
  this->timestampCP56 = timecp56;
}

std::variant<int64_t, double, std::string> EventOfProtectionEquipmentWithCP52Time2a::getValue() {
  int64_t result = (int64_t)this->value;
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t EventOfProtectionEquipmentWithCP52Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void EventOfProtectionEquipmentWithCP52Time2a::setValue(int value) {
  this->value = value;
}

int64_t EventOfProtectionEquipmentWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestampCP56);
}

std::shared_ptr<EventOfProtectionEquipmentWithCP52Time2a> EventOfProtectionEquipmentWithCP52Time2a::creatEventOfProtectionEquipmentWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 10;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<EventOfProtectionEquipmentWithCP52Time2a>();
  io->type = M_EP_TD_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value = msg[startIndex++];
  // cp16time2a
  io->timestampCP16.resize(2);
  for (int i = 0; i < 2; i++)
    io->timestampCP16[i] = msg[startIndex++];
  // cp56time2a
  io->timestampCP56.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestampCP56[i] = msg[startIndex++];

  return io;
}

PackedEventOfProtectionEquipmentWithCP52Time2a::PackedEventOfProtectionEquipmentWithCP52Time2a(int ioa, uint8_t event, QualityDescriptor quality,
                                                                                               const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56) {
  this->type = M_EP_TE_1;
  this->addr = ioa;
  this->value = event;
  this->quality = quality;
  this->timestampCP16 = timecp16;
  this->timestampCP56 = timecp56;
}

std::variant<int64_t, double, std::string> PackedEventOfProtectionEquipmentWithCP52Time2a::getValue() {
  int64_t result = (int64_t)this->value;
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t PackedEventOfProtectionEquipmentWithCP52Time2a::getQuality() {
  return quality;
}

void PackedEventOfProtectionEquipmentWithCP52Time2a::setValue(int value) {
  this->value = value;
}

int64_t PackedEventOfProtectionEquipmentWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestampCP56);
}

std::shared_ptr<PackedEventOfProtectionEquipmentWithCP52Time2a> PackedEventOfProtectionEquipmentWithCP52Time2a::creatPackedEventOfProtectionEquipmentWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 11;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<PackedEventOfProtectionEquipmentWithCP52Time2a>();
  io->type = M_EP_TE_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value = msg[startIndex++];
  io->quality = (QualityDescriptor)msg[startIndex++];
  // cp16time2a
  io->timestampCP16.resize(2);
  for (int i = 0; i < 2; i++)
    io->timestampCP16[i] = msg[startIndex++];
  // cp56time2a
  io->timestampCP56.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestampCP56[i] = msg[startIndex++];

  return io;
}

PackedOutputCircuitInfoWithCP52Time2a::PackedOutputCircuitInfoWithCP52Time2a(int ioa, uint8_t event, QualityDescriptor quality,
                                                                             const std::vector<uint8_t>& timecp16, const std::vector<uint8_t>& timecp56) {
  this->type = M_EP_TF_1;
  this->addr = ioa;
  this->value = event;
  this->quality = quality;
  this->timestampCP16 = timecp16;
  this->timestampCP56 = timecp56;
}

std::variant<int64_t, double, std::string> PackedOutputCircuitInfoWithCP52Time2a::getValue() {
  int64_t result = (int64_t)this->value;
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t PackedOutputCircuitInfoWithCP52Time2a::getQuality() {
  return quality;
}

void PackedOutputCircuitInfoWithCP52Time2a::setValue(int value) {
  this->value = value;
}

int64_t PackedOutputCircuitInfoWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestampCP56);
}

std::shared_ptr<PackedOutputCircuitInfoWithCP52Time2a> PackedOutputCircuitInfoWithCP52Time2a::creatPackedOutputCircuitInfoWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 11;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<PackedOutputCircuitInfoWithCP52Time2a>();
  io->type = M_EP_TF_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value = msg[startIndex++];
  io->quality = (QualityDescriptor)msg[startIndex++];
  // cp16time2a
  io->timestampCP16.resize(7);
  for (int i = 0; i < 2; i++)
    io->timestampCP16[i] = msg[startIndex++];
  // cp56time2a
  io->timestampCP56.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestampCP56[i] = msg[startIndex++];

  return io;
}

IntegratedTotals::IntegratedTotals(int ioa, const std::vector<uint8_t>& value) {
  this->type = M_IT_NA_1;
  this->addr = ioa;
  this->value = value;
}

std::variant<int64_t, double, std::string> IntegratedTotals::getValue() {
  std::string result = "";
  for (int i = 0; i < 5; i++) {
    result += std::to_string(this->value[i]);
  }
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t IntegratedTotals::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void IntegratedTotals::setValue(const std::vector<uint8_t>& value) {
  this->value = value;
}

std::shared_ptr<IntegratedTotals> IntegratedTotals::creatIntegratedTotals(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 5;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<IntegratedTotals>();
  io->type = M_IT_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }

  io->value.resize(5);
  for (int i = 0; i < 5; i++)
    io->value[i] = msg[startIndex++];

  return io;
}

IntegratedTotalsWithCP56Time2a::IntegratedTotalsWithCP56Time2a(int ioa, const std::vector<uint8_t>& value, const std::vector<uint8_t>& timestamp) {
  this->type = M_IT_TB_1;
  this->addr = ioa;
  this->value = value;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> IntegratedTotalsWithCP56Time2a::getValue() {
  std::string result = "";
  for (int i = 0; i < 5; i++) {
    result += std::to_string(this->value[i]);
  }
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t IntegratedTotalsWithCP56Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void IntegratedTotalsWithCP56Time2a::setValue(const std::vector<uint8_t>& value) {
  this->value = value;
}

int64_t IntegratedTotalsWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<IntegratedTotalsWithCP56Time2a> IntegratedTotalsWithCP56Time2a::creatIntegratedTotalsWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex, bool isSequence) {
  int minSize = startIndex + 12;
  if (!isSequence)
    minSize += appLayer.sizeOfIOA;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<IntegratedTotalsWithCP56Time2a>();
  io->type = M_IT_NA_1;
  if (!isSequence) {
    io->getAddrFromBuff(appLayer, msg, startIndex);
    startIndex += appLayer.sizeOfIOA;
  }
  io->value.resize(5);
  for (int i = 0; i < 5; i++)
    io->value[i] = msg[startIndex++];
  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex++];
  return io;
}

SingleCommand::SingleCommand(int ioa, bool command, bool isSelect, int qu) {
  this->type = C_SC_NA_1;
  this->addr = ioa;
  uint8_t sco = (qu & 0x1f) * 4;
  if (command)
    sco |= 0x01;
  if (isSelect)
    sco |= 0x80;
  this->value = sco;
}

std::variant<int64_t, double, std::string> SingleCommand::getValue() {
  bool result = (this->value & 0x01 == 0x01);
  return std::variant<int64_t, double, std::string>((int64_t)result);
}

uint8_t SingleCommand::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void SingleCommand::setValue(bool value) {
  this->value = (uint8_t)value;
}

bool SingleCommand::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 1 : (param.sizeOfIOA + 1);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte(value);
  return true;
}

std::shared_ptr<SingleCommand> SingleCommand::creatSingleCommand(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 1;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SingleCommand>();
  io->type = C_SC_NA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex];
  return io;
}

DoubleCommand::DoubleCommand(int ioa, int command, bool isSelect, int qu) {
  this->type = C_DC_NA_1;
  this->addr = ioa;
  uint8_t dcq = (qu & 0x1f) * 4;
  dcq += (uint8_t)(command & 0x03);
  if (isSelect)
    dcq |= 0x80;
  this->value = dcq;
}

std::variant<int64_t, double, std::string> DoubleCommand::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)value);
}

uint8_t DoubleCommand::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

std::shared_ptr<DoubleCommand> DoubleCommand::creatDoubleCommand(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 1;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<DoubleCommand>();
  io->type = C_DC_NA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex];
  return io;
}

bool DoubleCommand::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 1 : (param.sizeOfIOA + 1);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte((uint8_t)value);
  return true;
}

SingleCommandWithCP52Time2a::SingleCommandWithCP52Time2a(int ioa, bool command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp) {
  this->type = C_SC_TA_1;
  this->addr = ioa;
  uint8_t sco = (qu & 0x1f) * 4;
  if (command)
    sco |= 0x01;
  if (isSelect)
    sco |= 0x80;
  this->value = sco;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> SingleCommandWithCP52Time2a::getValue() {
  bool result = (this->value & 0x01 == 0x01);
  return std::variant<int64_t, double, std::string>((int64_t)result);
}

uint8_t SingleCommandWithCP52Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

int64_t SingleCommandWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<SingleCommandWithCP52Time2a> SingleCommandWithCP52Time2a::creatSingleCommandWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 8;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SingleCommandWithCP52Time2a>();
  io->type = C_SC_TA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];
  return io;
}

bool SingleCommandWithCP52Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 8 : (param.sizeOfIOA + 8);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte((uint8_t)value);
  frame.appendBytes(timestamp.data(), 7);
  return true;
}

DoubleCommandWithCP52Time2a::DoubleCommandWithCP52Time2a(int ioa, int command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp) {
  this->type = C_DC_TA_1;
  this->addr = ioa;
  uint8_t dcq = (qu & 0x1f) * 4;
  dcq += (uint8_t)(command & 0x03);
  if (isSelect)
    dcq |= 0x80;
  this->value = dcq;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> DoubleCommandWithCP52Time2a::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)value);
}

uint8_t DoubleCommandWithCP52Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

int64_t DoubleCommandWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<DoubleCommandWithCP52Time2a> DoubleCommandWithCP52Time2a::creatDoubleCommandWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 8;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<DoubleCommandWithCP52Time2a>();
  io->type = C_DC_TA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];
  return io;
}

bool DoubleCommandWithCP52Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 8 : (param.sizeOfIOA + 8);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte((uint8_t)value);
  frame.appendBytes(timestamp.data(), 7);
  return true;
}

StepCommand::StepCommand(int ioa, int command, bool isSelect, int qu) {
  this->type = C_RC_NA_1;
  this->addr = ioa;
  uint8_t dcq = (qu & 0x1f) * 4;
  dcq += (uint8_t)(command & 0x03);
  if (isSelect)
    dcq |= 0x80;
  this->value = dcq;
}

std::variant<int64_t, double, std::string> StepCommand::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)value);
}

uint8_t StepCommand::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void StepCommand::setValue(int value) {
  this->value = (uint8_t)value;
}

std::shared_ptr<StepCommand> StepCommand::creatStepCommand(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 1;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<StepCommand>();
  io->type = C_RC_NA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex];
  return io;
}

bool StepCommand::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 1 : (param.sizeOfIOA + 1);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte((uint8_t)value);
  return true;
}

StepCommandWithCP52Time2a::StepCommandWithCP52Time2a(int ioa, int command, bool isSelect, int qu, const std::vector<uint8_t>& timestamp) {
  this->type = C_RC_TA_1;
  this->addr = ioa;
  uint8_t dcq = (qu & 0x1f) * 4;
  dcq += (uint8_t)(command & 0x03);
  if (isSelect)
    dcq |= 0x80;
  this->value = dcq;
  this->timestamp = timestamp;
}
std::variant<int64_t, double, std::string> StepCommandWithCP52Time2a::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)value);
}

uint8_t StepCommandWithCP52Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void StepCommandWithCP52Time2a::setValue(int value) {
  this->value = value;
}

int64_t StepCommandWithCP52Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<StepCommandWithCP52Time2a> StepCommandWithCP52Time2a::creatStepCommandWithCP52Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 8;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<StepCommandWithCP52Time2a>();
  io->type = C_RC_TA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

bool StepCommandWithCP52Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 8 : (param.sizeOfIOA + 8);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.setNextByte((uint8_t)value);
  frame.appendBytes(timestamp.data(), 7);
  return true;
}

SetpointCommandNormalized::SetpointCommandNormalized(int ioa, float value, bool isSelect, int quality) {
  this->type = C_SE_NA_1;
  this->addr = ioa;
  int scaledValue = (int)((value * 32767.5) - 0.5);
  setScaledValue(this->value, scaledValue);
  uint8_t qos = quality;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
}

std::variant<int64_t, double, std::string> SetpointCommandNormalized::getValue() {
  float result = (float)(getScaledValue(this->value) / 32767.f);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t SetpointCommandNormalized::getQuality() {
  return quality;
}

void SetpointCommandNormalized::setValue(float value) {
  //归一化值范围：-1～1
  if (value > 1.0f)
    value = 1.0f;
  else if (value < -1.0f)
    value = -1.0f;
  int scaledValue = (int)(value * 32767.f);
  setScaledValue(this->value, scaledValue);
}

std::shared_ptr<SetpointCommandNormalized> SetpointCommandNormalized::creatSetpointCommandNormalized(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 3;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandNormalized>();
  io->type = C_SE_NA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = msg[startIndex];

  return io;
}

bool SetpointCommandNormalized::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 3 : (param.sizeOfIOA + 3);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.appendBytes(value.data(), 2);
  frame.setNextByte(quality);
  return true;
}

SetpointCommandScaled::SetpointCommandScaled(int ioa, int value, bool isSelect, int quality) {
  this->type = C_SE_NB_1;
  this->addr = ioa;
  setScaledValue(this->value, value);
  uint qos = quality;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
}

std::variant<int64_t, double, std::string> SetpointCommandScaled::getValue() {
  int val = getScaledValue(value);
  return std::variant<int64_t, double, std::string>((int64_t)val);
}

void SetpointCommandScaled::setValue(int value) {
  setScaledValue(this->value, value);
}

uint8_t SetpointCommandScaled::getQuality() {
  return quality;
}

std::shared_ptr<SetpointCommandScaled> SetpointCommandScaled::creatSetpointCommandScaled(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 3;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandScaled>();
  io->type = C_SE_NB_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = msg[startIndex];

  return io;
}

bool SetpointCommandScaled::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 3 : (param.sizeOfIOA + 3);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.appendBytes(value.data(), 2);
  frame.setNextByte(quality);
  return true;
}

SetpointCommandShort::SetpointCommandShort(int ioa, float value, bool isSelect, int quality) {
  this->type = C_SE_NC_1;
  this->addr = ioa;
  this->value = value;
  uint8_t qos = quality & 0x7f;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
}

std::variant<int64_t, double, std::string> SetpointCommandShort::getValue() {
  return std::variant<int64_t, double, std::string>(value);
}

uint8_t SetpointCommandShort::getQuality() {
  return quality;
}

void SetpointCommandShort::setValue(float value) {
  this->value = value;
}

std::shared_ptr<SetpointCommandShort> SetpointCommandShort::creatSetpointCommandShort(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 5;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandShort>();
  io->type = C_SE_NC_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  uint8_t* valueBytes = (uint8_t*)&(io->value);

  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

  io->quality = msg[startIndex];

  return io;
}

bool SetpointCommandShort::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 5 : (param.sizeOfIOA + 5);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  uint8_t* valueBytes = (uint8_t*)&(value);

  frame.appendBytes(valueBytes, 4);
  frame.setNextByte(quality);
  return true;
}

Bitstring32Command::Bitstring32Command(int ioa, uint32_t value) {
  this->type = C_BO_NA_1;
  this->addr = ioa;
  this->value = value;
}

uint8_t Bitstring32Command::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

std::variant<int64_t, double, std::string> Bitstring32Command::getValue() {
  std::variant<int64_t, double, std::string> result = (int64_t)value;
}

void Bitstring32Command::setValue(int value) {
  this->value = (uint32_t)value;
}

std::shared_ptr<Bitstring32Command> Bitstring32Command::creatBitstring32Command(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 4;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<Bitstring32Command>();
  io->type = C_BO_NA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  uint8_t* valueBytes = (uint8_t*)&(io->value);

  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

  return io;
}

bool Bitstring32Command::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 5 : (param.sizeOfIOA + 5);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  uint8_t* valueBytes = (uint8_t*)&(value);

  frame.appendBytes(valueBytes, 4);
  return true;
}

SetpointCommandNormalizedWithCP56Time2a::SetpointCommandNormalizedWithCP56Time2a(int ioa, float value, bool isSelect, int quality, const std::vector<uint8_t>& timestamp) {
  this->type = C_SE_TA_1;
  this->addr = ioa;
  int scaledValue = (int)((value * 32767.5) - 0.5);
  setScaledValue(this->value, scaledValue);
  uint8_t qos = quality;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> SetpointCommandNormalizedWithCP56Time2a::getValue() {
  float result = (float)(getScaledValue(this->value) / 32767.f);
  return std::variant<int64_t, double, std::string>(result);
}

uint8_t SetpointCommandNormalizedWithCP56Time2a::getQuality() {
  return quality;
}

void SetpointCommandNormalizedWithCP56Time2a::setValue(float value) {
  //归一化值范围：-1～1
  if (value > 1.0f)
    value = 1.0f;
  else if (value < -1.0f)
    value = -1.0f;
  int scaledValue = (int)(value * 32767.f);
  setScaledValue(this->value, scaledValue);
}

int64_t SetpointCommandNormalizedWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<SetpointCommandNormalizedWithCP56Time2a> SetpointCommandNormalizedWithCP56Time2a::creatSetpointCommandNormalizedWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 10;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandNormalizedWithCP56Time2a>();
  io->type = C_SE_TA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

bool SetpointCommandNormalizedWithCP56Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 10 : (param.sizeOfIOA + 10);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.appendBytes(value.data(), 2);
  frame.setNextByte(quality);
  frame.appendBytes(timestamp.data(), 7);
  return true;
}

SetpointCommandScaledWithCP56Time2a::SetpointCommandScaledWithCP56Time2a(int ioa, int value, bool isSelect, int qualit, const std::vector<uint8_t>& timestamp) {
  this->type = C_SE_TB_1;
  this->addr = ioa;
  setScaledValue(this->value, value);
  uint qos = quality;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
}

std::variant<int64_t, double, std::string> SetpointCommandScaledWithCP56Time2a::getValue() {
  int val = getScaledValue(value);
  return std::variant<int64_t, double, std::string>((int64_t)val);
}

uint8_t SetpointCommandScaledWithCP56Time2a::getQuality() {
  return quality;
}

void SetpointCommandScaledWithCP56Time2a::setValue(int value) {
  setScaledValue(this->value, value);
}

int64_t SetpointCommandScaledWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<SetpointCommandScaledWithCP56Time2a> SetpointCommandScaledWithCP56Time2a::creatSetpointCommandScaledWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 10;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandScaledWithCP56Time2a>();
  io->type = C_SE_TB_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  io->value.resize(2);
  io->value[0] = msg[startIndex++];
  io->value[1] = msg[startIndex++];

  io->quality = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

bool SetpointCommandScaledWithCP56Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 10 : (param.sizeOfIOA + 10);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  frame.appendBytes(value.data(), 2);
  frame.setNextByte(quality);
  frame.appendBytes(timestamp.data(), 7);
  return true;
}

SetpointCommandShortWithCP56Time2a::SetpointCommandShortWithCP56Time2a(int ioa, float value,
                                                                       bool isSelect, int quality, const std::vector<uint8_t>& timestamp) {
  this->type = C_SE_TC_1;
  this->addr = ioa;
  this->value = value;
  uint8_t qos = quality & 0x7f;
  if (isSelect)
    qos |= 0x80;
  this->quality = qos;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> SetpointCommandShortWithCP56Time2a::getValue() {
  return std::variant<int64_t, double, std::string>(value);
}

uint8_t SetpointCommandShortWithCP56Time2a::getQuality() {
  return quality;
}

void SetpointCommandShortWithCP56Time2a::setValue(float value) {
  this->value = value;
}

int64_t SetpointCommandShortWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<SetpointCommandShortWithCP56Time2a> SetpointCommandShortWithCP56Time2a::creatSetpointCommandShortWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 12;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<SetpointCommandShortWithCP56Time2a>();
  io->type = C_SE_TC_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  uint8_t* valueBytes = (uint8_t*)&(io->value);

  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

  io->quality = msg[startIndex++];

  io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];

  return io;
}

bool SetpointCommandShortWithCP56Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 12 : (param.sizeOfIOA + 12);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  uint8_t* valueBytes = (uint8_t*)&(value);

  frame.appendBytes(valueBytes, 4);
  frame.setNextByte(quality);

  frame.appendBytes(timestamp.data(), 7);
  return true;
}

Bitstring32CommandWithCP56Time2a::Bitstring32CommandWithCP56Time2a(int ioa, uint32_t value, const std::vector<uint8_t>& timestamp) {
  this->type = C_BO_TA_1;
  this->addr = ioa;
  this->value = value;
  this->timestamp = timestamp;
}

std::variant<int64_t, double, std::string> Bitstring32CommandWithCP56Time2a::getValue() {
  return std::variant<int64_t, double, std::string>((int64_t)0);
}

uint8_t Bitstring32CommandWithCP56Time2a::getQuality() {
  return QualityDescriptor::IEC60870_QUALITY_GOOD;
}

void Bitstring32CommandWithCP56Time2a::setValue(uint32_t value) {
  this->value = value;
}

int64_t Bitstring32CommandWithCP56Time2a::getTimestampOfIO() {
  return CP56Time2aToMsTimestamp(timestamp);
}

std::shared_ptr<Bitstring32CommandWithCP56Time2a> Bitstring32CommandWithCP56Time2a::creatBitstring32CommandWithCP56Time2a(
    const CS101_AppLayerParameters& appLayer, const std::vector<uint8_t> msg, int msgSize, int startIndex) {
  int minSize = startIndex + appLayer.sizeOfIOA + 11;
  if (minSize > msgSize) {
    return nullptr;
  }
  auto io = std::make_shared<Bitstring32CommandWithCP56Time2a>();
  io->type = C_BO_TA_1;

  io->getAddrFromBuff(appLayer, msg, startIndex);
  startIndex += appLayer.sizeOfIOA;

  uint8_t* valueBytes = (uint8_t*)&(io->value);

  valueBytes[0] = msg[startIndex++];
  valueBytes[1] = msg[startIndex++];
  valueBytes[2] = msg[startIndex++];
  valueBytes[3] = msg[startIndex++];

io->timestamp.resize(7);
  for (int i = 0; i < 7; i++)
    io->timestamp[i] = msg[startIndex + i];
}

bool Bitstring32CommandWithCP56Time2a::encode(IEC104frame& frame, CS101_AppLayerParameters& param, bool isSequence) {
  int size = isSequence ? 12 : (param.sizeOfIOA + 12);
  if (frame.getSpaceLeft() < size) {
    return false;
  }
  encodeBase(frame, param, isSequence);
  uint8_t* valueBytes = (uint8_t*)&(value);

  frame.appendBytes(valueBytes, 4);

  frame.appendBytes(timestamp.data(), 7);
  return true;
}