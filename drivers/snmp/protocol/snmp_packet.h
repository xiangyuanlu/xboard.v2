
#pragma once

#include <list>
#include <string>

#include "check/check.h"
#include "command.h"
#include "packet.h"

#include <libsnmp.h>
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/auth_priv.h"
#include "snmp_pp/snmpmsg.h"

#ifdef SNMP_PP_NAMESPACE
using namespace Snmp_pp;
#endif

// snmp无float
enum SnmpValueType : unsigned char
{
  SVInt = 1,
  SVFloat,
  SVString
};

class SnmpRequestPacket : public PacketBase {
  friend class SnmpCommand;

  public:
  SnmpRequestPacket(CommandType mode, std::string version, std::string community, std::string ip, std::string port);
  int pack() override;
  int unpack() override;
  int prewrap();
  int wrap();
  Pdu &getpdu(){return pdu;}
  v3MP * getv3pm(){return v3_MP;}
  void freeV3mp(){if(v3_MP){delete v3_MP;v3_MP=NULL;}};
  SnmpTarget &gettarget(){return target;}
  UTarget &getUTarget(){return utarget;}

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
  Pdu pdu;  // construct a Pdu object

  v3MP *v3_MP;
  UTarget utarget;
  SnmpTarget target;
  bool wrapped = false;
  bool prewrapped = false;
  OctetStr privPassword;
  OctetStr authPassword;
  OctetStr secName;
  int secModel;
  int secLevel;
  OctetStr cName="";
  OctetStr cEngineID;
  long authPROTO;
  long privPROTO;
};

class SnmpResponsePacket : public PacketBase {
  public:
  int pack() override;
  int unpack() override;
};
