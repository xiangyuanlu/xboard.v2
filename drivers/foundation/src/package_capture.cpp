#include <absl/strings/str_format.h>
#include <package_capture.h>

#include <nlohmann/json.hpp>
int PackageCapture::Start(const std::string& resId, const std::string& ip, int port, int time,
                          const std::string& cmds) {
  resId_ = resId;
  ipAddr_ = ip;
  port_ = port;
  duration_ = time;
  commandList_ = cmds;
  Stop();

  udpFd_ = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
  return 0;
}
int PackageCapture::Stop() {
  if (udpFd_ >= 0) {
    close(udpFd_);
    udpFd_ = -1;
  }
  return 0;
}

int PackageCapture::Capture(Command& cmd) {
  if (udpFd_ < 0) return -1;
  if (cmd.inTrace == false) return -2;

  int timeNow = std::time(nullptr);

  if ((timeNow < timeBegin_) || (timeNow - timeBegin_) > duration_ * 3600) {
    Stop();
    cmd.inTrace = false;
    return -3;
  }

  int cmdSts = cmd.cmdSts_ & 0xff;

  std::string logTrace = absl::StrFormat("command:%d,status:%d\n", cmd.id_, cmd.cmdSts_);

  if (cmdSts == CommandStatus::kStatusSendFail) {
  } else {
  }

  Send((uint8_t*)logTrace.data(), logTrace.size());
  return 0;
}

std::string PackageCapture::Status() {
  nlohmann::json jsData;
  jsData["commands"] = commandList_;
  jsData["duration"] = duration_;
  jsData["ip"] = ipAddr_;
  jsData["port"] = port_;
  jsData["resource_id"] = resId_;
  jsData["status"] = udpFd_ >= 0 ? 1 : 0;

  nlohmann::json js;

  js["error_code"] = "00";
  js["error_msg"] = "success";

  js["data"] = jsData;
  return js.dump();
}

int PackageCapture::Send(uint8_t* buffer, int len) {
  struct sockaddr_in destAddr;
  socklen_t socklen;

  destAddr.sin_family = AF_INET;
  destAddr.sin_addr.s_addr = inet_addr(ipAddr_.c_str());
  destAddr.sin_port = htons(port_);

  socklen = sizeof(destAddr);

  return sendto(udpFd_, buffer, len, MSG_NOSIGNAL, (struct sockaddr*)&destAddr, socklen);
}