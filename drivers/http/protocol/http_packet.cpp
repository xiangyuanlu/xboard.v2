#include "http_packet.h"

#include <absl/strings/str_replace.h>
HttpRequestPacket::HttpRequestPacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath,
                                     const std::string &ip, const int &port, const std::string &body,
                                     const std::string &check)
    : mode_(mode), reqMethod_(reqMethod), reqPath_(reqPath), ip_(ip), port_(port), body_(body), check_(check) {}

int HttpRequestPacket::pack() {
  if (mode_ == WriteCommand) {
    auto bodyNew = absl::StrReplaceAll(body_, {{args, "set_value"}});
    body_ = bodyNew;
  }

  req_ = "http://" + ip_ + ":" + std::to_string(port_) + reqPath_;
  buf.assign(req_.begin(), req_.end());

  return 0;
}
int HttpRequestPacket::unpack() { return 0; }

HttpResponsePacket::HttpResponsePacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath,
                                       const std::string &ip, const int &port, const std::string &body,
                                       const std::string &check) {}

int HttpResponsePacket::pack() { return 0; };
int HttpResponsePacket::unpack() {
  for (const auto &c : buf) {
    resp_ += c;
  }
  if (resp_.find(check_) == std::string::npos) {
    //支持在点表添加校验字段 通过字符串匹配
    return -1;
  }

  return 0;
};
