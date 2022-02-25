#include "snmp_packet.h"

#include <libsnmp.h>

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

SnmpRequestPacket::SnmpRequestPacket(std::string version, std::string community, std::string ip, std::string port) {
  ver_ = version;
  comm_ = community;
  dst_ip = inet_addr(ip.c_str());
  dst_port = std::atoi(port.c_str());
  req_id = MIN_RID;
}

int SnmpRequestPacket::pack() {
  SnmpMessage snmpmsg;
  Pdu pdu;  // construct a Pdu object
  Vb vb;
  snmp_version version = version2c;
  OctetStr community(comm_.c_str());

  for (auto& oid_str : oidList_) {
    Oid oid(oid_str.c_str());  // default is sysDescr
    if (oid.valid()) {
      vb.set_oid(oid);  // set the Oid portion of the Vb
      pdu += vb;
    }
  }

  pdu.set_type(sNMP_PDU_GET);
  pdu.set_error_index(0);
  pdu.set_request_id(req_id++);
  req_id = (req_id > MAX_RID) ? MIN_RID : req_id;

  if (!pdu.valid()) {
    return SNMP_CLASS_INVALID_PDU;
  }

  int status = snmpmsg.load(pdu, community, version);
  if (status != SNMP_CLASS_SUCCESS) {
    // log_error
    return status;
  }
  // tcp socket
  // int t_msg_len = snmpmsg.len();
  // buf.resize(msg_len);
  // uint8_t* t_msg_data = snmpmsg.data();
  // for (int i = 0; i < msg_len; i++) {
  //   buf[i] = t_msg_data[i];
  // }
  // return (t_msg_len);

  int msg_len = snmpmsg.len();
  buf.resize(6 + msg_len);
  buf[0] = (dst_ip >> 24) & 0xff;
  buf[1] = (dst_ip >> 16) & 0xff;
  buf[2] = (dst_ip >> 8) & 0xff;
  buf[3] = (dst_ip >> 0) & 0xff;

  buf[4] = (dst_port >> 8) & 0xff;
  buf[5] = (dst_port >> 0) & 0xff;

  uint8_t* msg_data = snmpmsg.data();
  for (int i = 0; i < msg_len; i++) {
    buf[i + 6] = msg_data[i];
  }
  return (6 + msg_len);
}

int SnmpRequestPacket::unpack() { return 0; }

int SnmpResponsePacket::pack() { return 0; }
int SnmpResponsePacket::unpack() {
  int size = buf.size();
  if (size > 2 && (buf[size - 1] == 0x0d)) {
    return size;
  }
  return 0;
}