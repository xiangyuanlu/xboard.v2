#include "http_packet.h"
#include <nlohmann/json.hpp>
#include <absl/strings/ascii.h>
#include <absl/strings/str_replace.h>
HttpRequestPacket::HttpRequestPacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip, const int &port,
                                     const std::string &body, const std::string &check)
    : mode_(mode), reqMethod_(reqMethod), reqPath_(reqPath), ip_(ip), port_(port), body_(body), check_(check) {}

int HttpRequestPacket::pack() {
  if (mode_ == WriteCommand) {
    std::string reqMethodStr = absl::AsciiStrToUpper(reqMethod_);
    if (reqMethodStr == "POST") {
      auto bodyNew = absl::StrReplaceAll(body_, {{"set_value", args}});
      body_ = bodyNew;
    } else {
      UpdateReqVars();
    }
  }

  req_ = "http://" + ip_ + ":" + std::to_string(port_) + reqPath_;
  buf.assign(req_.begin(), req_.end());

  return 0;
}
int HttpRequestPacket::unpack() { return 0; }

void HttpRequestPacket::UpdateReqVars() {
  if (reqPath_.find("get_event") != std::string::npos) {
    UpdateDacEventIndex();
  } else if (reqPath_.find("get_timegroup") != std::string::npos) {
    UpdateDacTimeGroupNo();
  }
}

void HttpRequestPacket::UpdateDacEventIndex() {
  if (args.empty()) {
    return;
  }

  nlohmann::json js;
  try {
    js = nlohmann::json::parse(args);
  } catch (const std::exception &e) {
    return;
  }

  std::map<std::string, int32_t> reqVars;
  if (js.find("record_index") != js.end()) {
    reqVars["record_index"] = js["record_index"];
  }
  if (js.find("alarm_index") != js.end()) {
    reqVars["alarm_index"] = js["alarm_index"];
  }
  for (auto& p : reqVars) {
    size_t keyIndex = reqPath_.find(p.first);
    if (keyIndex == std::string::npos) {
      continue;
    }
    size_t valueStart = reqPath_.find('=', keyIndex) + 1;
    size_t valueEnd = reqPath_.find('&', valueStart);
    if (valueEnd == std::string::npos) {
      valueEnd = reqPath_.size();
    }
    reqPath_.replace(valueStart, valueEnd - valueStart, std::to_string(p.second));
  }
}

void HttpRequestPacket::UpdateDacTimeGroupNo() {
  if (args.empty()) {
    return;
  }

  nlohmann::json js;
  try {
    js = nlohmann::json::parse(args);
  } catch (const std::exception &e) {
    return;
  }

  std::map<std::string, int32_t> reqVars;
  if (js.find("group_no") != js.end()) {
    reqVars["group_no"] = js["group_no"];
  }
  for (auto& p : reqVars) {
    size_t keyIndex = reqPath_.find(p.first);
    if (keyIndex == std::string::npos) {
      continue;
    }
    size_t valueStart = reqPath_.find('=', keyIndex) + 1;
    size_t valueEnd = reqPath_.find('&', valueStart);
    if (valueEnd == std::string::npos) {
      valueEnd = reqPath_.size();
    }
    reqPath_.replace(valueStart, valueEnd - valueStart, std::to_string(p.second));
  }
}

HttpResponsePacket::HttpResponsePacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip, const int &port,
                                       const std::string &body, const std::string &check) {}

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
