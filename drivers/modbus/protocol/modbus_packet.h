#pragma once

#include <string>

#include "check/check.h"
#include "packet.h"

using namespace drivers::check;

enum ModbusType
{
  kModbusRTU = 0,
  kModbusASCII = 1,
  kModbusTCP = 2,

  kModbusRTU_PDU = 10,
};

/*

标准ModbusRTU格式
请求包
addr(地址)1byte,code(功能码)1byte,起始寄存器 ，寄存器个数 ，crc16 字节


*/

class ModbusRequestPacket : public PacketBase {
  public:
  ModbusRequestPacket(const std::string& protocol, uint32_t addr, uint32_t code, uint32_t regBegin, uint32_t regSize);

  int pack() override;
  int unpack() override;

  private:
  private:
  ModbusType type;
  uint32_t addr_;      //地址
  uint32_t code_;      //功能码
  uint32_t regBegin_;  //起始寄存器
  uint32_t regNum_;    //寄存器数量

  CheckFunc check_ = nullptr;
};

class ModbusResponsePacket : public PacketBase {
  public:
  ModbusResponsePacket(const std::string& protocol, uint32_t addr, uint32_t code, uint32_t regBegin, uint32_t regSize);

  int pack() override;
  int unpack() override;

  private:
  private:
  ModbusType type;
  uint32_t addr_;      //地址
  uint32_t code_;      //功能码
  uint32_t regBegin_;  //起始寄存器
  uint32_t regNum_;    //寄存器数量

  CheckFunc check_ = nullptr;
};