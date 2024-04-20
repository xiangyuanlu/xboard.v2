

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
                                           const std::string& body,
                                           const std::string& tail) {
  header_ = header;
  body_ = body;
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
  int expectSz = header_.size() + body_.size() + tail_.size();
  if (sz < expectSz) {
    errMsg_ =
        "DATALEN_ERR|" + std::to_string(expectSz) + "|" + std::to_string(sz);
    return 0;
  } else if (sz > expectSz) {
    errMsg_ =
        "DATALEN_ERR|" + std::to_string(expectSz) + "|" + std::to_string(sz);
    return -1;
  }

  // 校验包头
  for (std::size_t i = 0; i < header_.size(); ++i) {
    if (buf[i] != header_[i]) {
      errMsg_ = "HEADER_ERR|" + std::to_string(header_[i]) + "|" +
                std::to_string(buf[i]);
      return -1;
    }
  }

  for (std::size_t i = 0; i < tail_.size(); ++i) {
    if (buf[sz - tail_.size() + i] != tail_[i]) {
      errMsg_ = "TAIL_ERR|" + std::to_string(tail_[i]) + "|" +
                std::to_string(buf[sz - tail_.size() + i]);
      return -1;
    }
  }

  // 校验包体
  std::size_t index = 0;
  for (std::size_t i = 0 + header_.size(); i < buf.size() - tail_.size();
       ++i, ++index) {
    if (('a' <= body_[index] && body_[index] <= 'z') ||
        ('A' <= body_[index] && body_[index] <= 'Z')) {
      if ((buf[i] < '0' || buf[i] > '9') && (buf[i] != ' ')) {
        errMsg_ = "BODY_ERR|" + std::to_string(body_[index]) + "|" +
                  std::to_string(buf[i]);
        return -1;
      }
      if (buf[i] == ' ') {
        std::size_t dotPos = body_.find_first_of('.', index);
        std::size_t spacePos = body_.find_first_of(' ', index);
        if ((dotPos == std::string::npos) || (dotPos == i + 1) ||
            (spacePos != std::string::npos && dotPos > spacePos)) {
          errMsg_ = "BODY_ERR|" + std::to_string(body_[index]) + "|" +
                    std::to_string(buf[i]);
          return -1;
        }
      }
    } else {
      if (buf[i] != body_[index]) {
        errMsg_ = "BODY_ERR|" + std::to_string(body_[index]) + "|" +
                  std::to_string(buf[i]);
        return -1;
      }
    }
  }

  return sz;
}