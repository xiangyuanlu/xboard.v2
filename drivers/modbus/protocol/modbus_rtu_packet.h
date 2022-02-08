#pragma once

#include "check/check.h"
#include "packet.h"

using namespace drivers::check;
class ModbusReadSendPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  public:
  int addr;
  int start_reg;
  int reg_num;
  int code;
  CheckFunc check_func;
};

class ModbusReadRecvPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  CheckFunc check_func;
};

// function code 01 02 03 04 send packet
class ModbusRtuReadSendPacket : public ModbusReadSendPacket {
  public:
  int pack() override;
  int unpack() override;
};

// function code 01 02 03 04 rec packet
class ModbusRtuReadRecvPacket : public ModbusReadRecvPacket {
  public:
  int pack() override;
  int unpack() override;
};

class ModbusRtuWriteSendPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;

  public:
  int addr;
  int start_reg;
  int reg_size;
  int code;
  CheckFunc check_func;
};

class ModbusRtuWriteRecvPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
  CheckFunc check_func;
};

class ModbusRtuDigitWriteSendPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};

class ModbusRtuDigitWriteRecvPacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
