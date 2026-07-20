#pragma once

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

BEGIN_TRANSFER_NAMESPACE

class UdpServerTransfer : public ITransfer {
  public:
  UdpServerTransfer(uint16_t port, int timeout = 1000);

  ~UdpServerTransfer() override;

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
  struct UdpDatagram {
    std::vector<uint8_t> payload;
    std::string source_ip;
    uint16_t source_port{0};
  };

  int EnsureServerSocket();
  int EnsureEventFd();
  int RecvDatagram(UdpDatagram &packet, int tmo_ms);
  bool PopPendingDatagram(UdpDatagram &packet, const std::map<std::string, std::string> *param);
  bool DatagramMatches(const UdpDatagram &packet, const std::map<std::string, std::string> *param) const;
  int CopyDatagramToBuffer(const UdpDatagram &packet, char *buf, size_t buf_len, bool with_source) const;
  int CopyDatagramToVector(const UdpDatagram &packet, std::vector<uint8_t> &buf, bool with_source) const;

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
  std::deque<UdpDatagram> pending_packets_;
  std::mutex pending_mutex_;
};

END_TRANSFER_NAMESPACE
