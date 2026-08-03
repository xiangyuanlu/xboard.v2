#pragma once

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

BEGIN_TRANSFER_NAMESPACE

class LuaUdpServerSubscription;

struct LuaUdpServerDatagram {
  std::vector<uint8_t> payload;
  std::string source_ip;
  uint16_t source_port{0};
};

class LuaUdpServerTransfer : public ITransfer {
  public:
  LuaUdpServerTransfer(uint16_t port, int timeout = 1000,
                       const std::string &source_ip = "",
                       uint16_t source_port = 0, size_t queue_depth = 1000);

  ~LuaUdpServerTransfer() override;

  int Flush() override;

  int Connect() override;

  int Close() override;

  int Send(const char *buf, size_t len) override;
  int SendWithParam(const std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param) override;

  int Recv(char *buf, size_t len) override;
  int Recv(char *buf, size_t buf_len, int tmo_ms);
  int RecvWithParam(std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param, int tmo_ms = 0) override;

  void Reset(const std::string &param) override;

  bool IsConnected() override;

 private:
  std::shared_ptr<LuaUdpServerSubscription> EnsureSubscription();
  int CopyDatagramToBuffer(const LuaUdpServerDatagram &packet, char *buf,
                           size_t buf_len, bool with_source) const;
  int CopyDatagramToVector(const LuaUdpServerDatagram &packet,
                           std::vector<uint8_t> &buf,
                           bool with_source) const;

  // 服务端端口
  uint16_t port_;

  // 读写数据超时时间
  int timeout_;

  // 主动上报设备路由条件；为空时作为当前监听端口的兜底订阅。
  std::string source_ip_;
  uint16_t source_port_;
  size_t queue_depth_;

  std::shared_ptr<LuaUdpServerSubscription> subscription_;
  mutable std::mutex subscription_mutex_;
};

END_TRANSFER_NAMESPACE
