#include "snmp_packet.h"

#include <libsnmp.h>

#include "log/log.h"
#include "snmp_pp/auth_priv.h"
#include "snmp_pp/collect.h"
#include "snmp_pp/notifyqueue.h"
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/snmpmsg.h"
#include "snmp_pp/uxsnmp.h"
#ifdef SNMP_PP_NAMESPACE
using namespace Snmp_pp;
#endif

const long MIN_RID = 1000;
const long MAX_RID = 32767;

SnmpRequestPacket::SnmpRequestPacket(CommandType mode, std::string version, std::string community, std::string ip, std::string port) {
  mode_ = mode;
  ver_ = version;
  comm_ = community;
  req_ip_ = ip;
  req_port_ = port;
  req_id = MIN_RID;
}

int SnmpRequestPacket::pack() {
  // get包不重复组装
  if (CommandType::ReadCommand == mode_ && buf_len > 0) {
    return buf_len;
  }
  SnmpMessage snmpmsg;
  Pdu pdu;  // construct a Pdu object
  Vb vb;
  int ver_enum = 1;
  try {
    ver_enum = std::stoi(ver_);
  } catch (const std::exception& e) {
    Error("version format is wrong ver:{},use defalut v2c", ver_);
  }

  snmp_version version = snmp_version(ver_enum);
  OctetStr community(comm_.c_str());
  //读命令
  if (CommandType::ReadCommand == mode_) {
    for (auto&& oid_str : oidList_) {
      Oid oid(oid_str.c_str());  // default is sysDescr
      if (oid.valid()) {
        vb.set_oid(oid);  // set the Oid portion of the Vb
        pdu += vb;
      } else {
        continue;
      }
    }
    pdu.set_type(sNMP_PDU_GET);
  } else if (CommandType::WriteCommand == mode_) {
    switch (val_type_) {
      case SVInt: {
        if (0 == args.index()) {
          int val_i = std::get<0>(args);
          vb.set_value(val_i);
        }
      } break;
      case SVFloat: {
        if (1 == args.index()) {
          std::string d_str = std::to_string(std::get<1>(args));
          vb.set_value(d_str.c_str());
        }
      } break;
      case SVString: {
        if (2 == args.index()) {
          std::string v_str = std::get<2>(args);
          vb.set_value(v_str.c_str());
        }
      } break;
      default: {
        // log_error
        // return 0;
      }
    }
    //一条写命令，只有一个测点
    auto size = oidList_.size();
    auto oid_str = oidList_.front();
    Oid oid(oid_str.c_str());  // default is sysDescr
    if (oid.valid()) {
      vb.set_oid(oid);  // set the Oid portion of the Vb
      pdu += vb;
    }
    pdu.set_type(sNMP_PDU_SET);
  } else {
    // log_error
  }

  pdu.set_error_index(0);
  pdu.set_request_id(req_id++);
  req_id = (req_id > MAX_RID) ? MIN_RID : req_id;

  // if (!pdu.valid()) {
  //   log_error
  //     return SNMP_CLASS_INVALID_PDU;
  // }

  int status = snmpmsg.load(pdu, community, version);
  if (status != SNMP_CLASS_SUCCESS) {
    // log_error
    // return status;
  }

  if (!req_ip_.empty() && !req_port_.empty()) {
    uint32_t dst_ip = inet_addr(req_ip_.c_str());
    int dst_port = std::atoi(req_port_.c_str());
    int msg_len = snmpmsg.len();
    buf.resize(6 + msg_len);
    buf[0] = (dst_ip >> 24) & 0xff;
    buf[1] = (dst_ip >> 16) & 0xff;
    buf[2] = (dst_ip >> 8) & 0xff;
    buf[3] = (dst_ip >> 0) & 0xff;

    buf[4] = (dst_port >> 8) & 0xff;
    buf[5] = (dst_port >> 0) & 0xff;

    uint8_t* msg_data = snmpmsg.data();
    memcpy(&(buf[6]), msg_data, msg_len);
    // for (int i = 0; i < msg_len; i++) {
    //   buf[i + 6] = msg_data[i];
    // }
    buf_len = 6 + msg_len;
  } else {
    int msg_len = snmpmsg.len();
    buf.resize(msg_len);
    uint8_t* msg_data = snmpmsg.data();
    memcpy(&(buf[0]), msg_data, msg_len);
    buf_len = msg_len;
  }

  return buf_len;
}

int SnmpRequestPacket::unpack() { return 0; }

int SnmpResponsePacket::pack() { return 0; }
int SnmpResponsePacket::unpack() {
  int size = buf.size();
  if (size > 0) {
    return size;
  }
  return 0;
}