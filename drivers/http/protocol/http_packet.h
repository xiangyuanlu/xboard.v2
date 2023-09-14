#pragma once

#include <string>

#include "check/check.h"
#include "command.h"
#include "packet.h"
#include <mutex>
using namespace drivers::check;

enum HttpType {
  TGet = 0,   // http GET
  TPost = 1,  // http POST

};

class HttpRequestPacket : public PacketBase {
  friend class HttpCommand;

 public:
  HttpRequestPacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip,
                    const int &port, const std::string &body, const std::string &check);  //读取指令

  int pack() override;
  int unpack() override;

  std::string req_;
  std::string body_;

  private:
  void UpdateReqParams();
  void UpdateDacEventIndex();
  void UpdateDacTimeGroupNo();

 private:
  CommandType mode_;
  std::string reqMethod_;
  std::string reqPath_;
  std::string ip_;
  int port_;
  std::string check_;
  std::string args;  //写指令的参数
  std::mutex mtxCmdArgs_;
};

class HttpResponsePacket : public PacketBase {
  friend class HttpCommand;

 public:
  HttpResponsePacket(CommandType mode, const std::string &reqMethod, const std::string &reqPath, const std::string &ip,
                     const int &port, const std::string &body, const std::string &check);

  int pack() override;
  int unpack() override;

  std::string resp_;

 private:
  std::string ip_;
  int port_;
  std::string check_;  //点表提供的校验字段
};