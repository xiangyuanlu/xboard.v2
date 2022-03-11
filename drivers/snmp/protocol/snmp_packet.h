
#pragma once

#include <list>
#include <string>

#include "check/check.h"
#include "command.h"
#include "packet.h"

// snmp无float
enum SnmpValueType : unsigned char
{
  SVInt = 1,
  SVLong,
  SVFloat,
  SVString
};

class SnmpRequestPacket : public PacketBase {
  friend class SnmpCommand;

  public:
  SnmpRequestPacket(CommandType mode, std::string version, std::string community, std::string ip, std::string port);
  int pack() override;
  int unpack() override;

  private:
  std::string ver_;
  std::string comm_;
  std::list<std::string> oidList_;
  long req_id;
  std::string req_ip_;
  std::string req_port_;
  CommandType mode_;                                //读写模式
  std::variant<int64_t, double, std::string> args;  //写命令参数
  SnmpValueType val_type_;
  int buf_len = 0;
};

class SnmpResponsePacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
