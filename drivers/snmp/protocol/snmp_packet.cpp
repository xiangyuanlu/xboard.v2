

#include "snmp_packet.h"
SnmpRequestPacket::SnmpRequestPacket(std::string version, std::string community) {
  ver_ = version;
  comm_ = community;
}

int SnmpRequestPacket::pack() {
  //   std::string ver_;
  // std::string comm_;
  // // oid -> spot
  // std::unordered_map<std::string, std::shared_ptr<Spot>> spotMap_;
  //
  // oid;
  // ver_bind;
  // pdu;
  buf.resize(18);
  return 18;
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