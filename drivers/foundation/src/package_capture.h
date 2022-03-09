
#pragma once
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <string>

#include "command.h"
class PackageCapture {
 public:
  int Start(const std::string& resId, const std::string& ip, int port, int time, const std::string& cmds);
  int Stop();

  int Capture(Command& cmd);

  std::string Status();

 private:
  int Send(uint8_t* buffer, int len);

 private:
  std::string commandList_;
  int timeBegin_ = 0;
  int udpFd_ = -1;
  std::string resId_;
  std::string ipAddr_;
  int port_;
  int duration_;  //抓包持续时间，小时为单位
};