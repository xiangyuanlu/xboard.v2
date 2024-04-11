

#include "santak_packet.h"

SantakRequestPacket::SantakRequestPacket(CommandType mode, const std::string& cmdId) : mode_(mode), cmdId_(cmdId) {}
int SantakRequestPacket::pack() {
  int pkgSz = cmdId_.size() + 1;
  buf.resize(pkgSz);

  int sz = cmdId_.size();
  for (int i = 0; i < sz; i++) {
    buf[i] = cmdId_[i];
  }
  buf[pkgSz - 1] = '\r';

  return pkgSz;
}
int SantakRequestPacket::unpack() { return 0; }

SantakResponcePacket::SantakResponcePacket(const std::string& header,
                                           const std::string& rspFormat,
                                           const std::string& tail) {
  header_ = header;
  rspFormat_ = rspFormat;
  tail_ = tail;

  std::string oldStr = "<cr>";
  std::string newStr = "\r";
  std::size_t pos = tail.find(oldStr);
  if (pos != std::string::npos) {
    tail_.replace(pos, oldStr.length(), newStr);
  }
}
int SantakResponcePacket::pack() { return 0; }
int SantakResponcePacket::unpack() {
  int sz = buf.size();
  int szRepect = header_.size() + rspFormat_.size() + tail_.size();
  if (sz < (header_.size() + tail_.size())) {
    errMsg_ = "DATALEN_ERR|" + std::to_string(sz);
    return 0;
  }

  if (header_.empty()) {
    errMsg_ = "HEADER_ERR|EMPTY";
    return 0;
  }
  if (tail_.empty()) {
    errMsg_ = "TAIL_ERR|EMPTY";
    return 0;
  }

  // 校验包头
  for (std::size_t i = 0; i < header_.size(); ++i) {
    if (buf[i] != header_[i]) {
      errMsg_ = "HEADER_ERR|" + std::to_string(header_[i]) + "|" +
                std::to_string(buf[i]);
      return 0;
    }
  }

  for (std::size_t i = 0; i < tail_.size(); ++i) {
    if (buf[sz - tail_.size() + i] != tail_[i]) {
      errMsg_ = "TAIL_ERR|" + std::to_string(tail_[i]) + "|" +
                std::to_string(buf[sz - tail_.size() + i]);
      return 0;
    }
  }

  if (sz == szRepect) {
    return sz;
  } else {
    errMsg_ =
        "DATALEN_ERR|" + std::to_string(szRepect) + "|" + std::to_string(sz);
  }

  return 0;
}