#pragma once

#include "../../pkg/packet.h"

//读发送
class ModbusRtuReadSendPacket : public PacketBase {
 public:
  int addr;
  int start_reg;
  int len;
  int code;
};

class ModbusRtuReadRecvPacket : public PacketBase {};

class ModbusRtuWriteSendPacket : public PacketBase {};

class ModbusRtuWriteRecvPacket : public PacketBase {};

class ModbusRtuDigitWriteSendPacket : public PacketBase {};

class ModbusRtuDigitWriteRecvPacket : public PacketBase {};
