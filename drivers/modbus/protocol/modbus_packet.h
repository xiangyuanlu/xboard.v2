#pragma once

#include <string>

#include "check/check.h"
#include "command.h"
#include "packet.h"
using namespace drivers::check;

enum ModbusType
{
  kModbusRTU = 0,    //标准ModbusRTU
  kModbusASCII = 1,  //标准ModbusASCII
  kModbusTCP = 2,    //标准ModbusTCP

  kModbusRTU_PDU = 10,   // ModbusRTU 变种，
  kModbusRTU_HALF = 11,  // ModbusRTU 变种，03，04功能码只有1个字节长度
};

/*

标准ModbusRTU格式
请求包
addr(地址)1byte,code(功能码)1byte,起始寄存器 ，寄存器个数 ，crc16 字节


*/

class ModbusRequestPacket : public PacketBase {
  friend class ModbusCommand;

  public:
  ModbusRequestPacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin,
                      int regSize);  //读取指令

  int pack() override;
  int unpack() override;

  private:
  bool Merge(uint regBegin, uint regEnd);

  private:
  static uint8_t HexMap[];
  ModbusType type_;
  std::string protocol_;
  uint32_t addr_;      //地址
  uint32_t code_;      //功能码
  uint32_t regBegin_;  //起始寄存器
  uint32_t regNum_;    //寄存器数量

  CheckFunc check_ = nullptr;

  CommandType mode_;  // Modbus读写模式
  std::string args;   //写指令的参数
};

class ModbusResponsePacket : public PacketBase {
  friend class ModbusCommand;

  public:
  ModbusResponsePacket(CommandType mode, const std::string& protocol, int addr, int code, int regBegin, int regSize);

  int pack() override;
  int unpack() override;

  private:
  //获取寄存器在返回的数据包中的bit偏移量
  int GetRegisterBitOffset(uint32_t regBegin);

  /*获取但个寄存器所占的bit位数，这个长度根据不同的功能码表示不同的长度：功能码的格式为 XXCC (16进制)
CC 代表通用的功能码：比如 01 02 03 04 05 06
XX :0 按照通用的功能码计算，若>0,按照XX自定的Bit
 */
  int GetRegisterBitNum();

  bool Merge(uint regBegin, uint regEnd);  //检查加入一个测点是否是有效格式的请求包，主要是回包长度不能超过长度字节
  private:
  CommandType mode_;  // Modbus读写模式
  ModbusType type_;
  uint32_t addr_;       //地址
  uint32_t code_;       //功能码
  uint32_t regBegin_;   //起始寄存器
  uint32_t regNum_;     //寄存器数量
  uint8_t headerSize_ = 3;      //返回数据包的长度， addr+func+size
  uint8_t mdbsHeaderSize_ = 6;  // modbus 固定头结构
  CheckFunc check_ = nullptr;
};