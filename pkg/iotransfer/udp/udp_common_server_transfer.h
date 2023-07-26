#pragma once
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
BEGIN_TRANSFER_NAMESPACE
class UdpCommonServerTransfer : public ITransfer {
 public:
  UdpCommonServerTransfer(uint16_t port, int timeout);
  ~UdpCommonServerTransfer() override;

  int Flush() override;

  int Connect() override;

  int Close() override;

  int Send(const char *buf, size_t len) override;
  void Reset(const std::string &param) override;
  bool IsConnected() override;
  int Recv(char *buf, size_t len) override;
  int Recv(char *buf, size_t buf_len, int tmo_ms);
  void Start();

  void Stop();

 private:
  void RecvThread();

 private:
  int port_;
  int sockfd_;
  std::shared_ptr<std::atomic_bool> running_;
  std::unique_ptr<std::thread> thread_;
  std::queue<std::string> queue_;
  std::mutex mutex_;
  int max_size_;
};
END_TRANSFER_NAMESPACE