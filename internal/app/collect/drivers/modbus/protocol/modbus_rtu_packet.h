#pragma once

#include "../../pkg/packet.h"

// function code 01 02 03 04 send packet
class ModbusRtuReadSendPacket : public PacketBase
{
public:
  int pack() override;
  int unpack() override;

public:
  int addr;
  int start_reg;
  int reg_size;
  int code;
};

// function code 01 02 03 04 rec packet
class ModbusRtuReadRecvPacket : public PacketBase
{
public:
  int pack() override;
  int unpack() override;
};

class ModbusRtuWriteSendPacket : public PacketBase
{
};

class ModbusRtuWriteRecvPacket : public PacketBase
{
};

class ModbusRtuDigitWriteSendPacket : public PacketBase
{
};

class ModbusRtuDigitWriteRecvPacket : public PacketBase
{
};
