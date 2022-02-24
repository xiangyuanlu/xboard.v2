

#include "santak_packet.h"

SantakRequestPacket::SantakRequestPacket(CommandType mode, const std::string& cmdId) : mode_(mode), cmdId_(cmdId) {}
int SantakRequestPacket::pack() {
  int pkgSz = 1 + cmdId_.size() + 1;
  buf.resize(pkgSz);

  buf[0] = '(';
  int sz = cmdId_.size();
  for (int i = 0; i < sz; i++) {
    buf[1 + i] = cmdId_[i];
  }
  buf[pkgSz - 1] = '\r';

  return pkgSz;
}
int SantakRequestPacket::unpack() { return 0; }

int SantakResponcePacket::pack() { return 0; }
int SantakResponcePacket::unpack() {
  int sz = buf.size();
  if ((sz > 0) && (buf[sz - 1] == '\r')) {
    return sz;
  }

  return 0;
}