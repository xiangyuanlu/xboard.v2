#pragma once

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

BEGIN_TRANSFER_NAMESPACE

class UdpServerTransfer : public ITransfer {
  public:
  UdpServerTransfer(uint16_t port, int timeout = 1000);

  ~UdpServerTransfer() override;

  int Flush() override;

  int Connect() override;

  int Close() override;

  int Send(const char *buf, size_t len) override;

  int Recv(char *buf, size_t len) override;
  int Recv(char *buf, size_t buf_len, int tmo_ms);

  void Reset(const std::string &param) override;

  bool IsConnected() override;

  private:
  // TCP服务器的IP地址，暂不支持域名
  char addr_[MAX_NAME];

  // 服务端端口
  uint16_t port_;

  // 读写数据超时时间
  int timeout_;

  // socket文件句柄
  int udp_socket_fd_;
  // socket server文件句柄
  int server_fd_;

  int eventfd_;
};

END_TRANSFER_NAMESPACE
