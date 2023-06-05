

#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>

#include <queue>
#include <string>
#include <thread>
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

BEGIN_TRANSFER_NAMESPACE

class TcpServerTransfer : public ITransfer {
  public:
  TcpServerTransfer(uint16_t port, int timeout = 1000);
  virtual ~TcpServerTransfer();

  // ITransfer接口的TCP方式实现
  int Connect();
  int Close();
  int Send(const char* buf, size_t len);
  int Recv(char* buf, size_t len);
  int Recv(char* buf, size_t buf_len, int tmo_ms);
  int Flush();
  void Destroy();
  bool IsConnected();

  void Reset(const std::string& param);

  private:
  // 设置TCP为非阻塞，NODEALY、NOLIGER
  int SetSockets();
  bool isConnectd();

  private:
  int16_t port_;  // 服务端端口

  int timeout_;  // 读写数据超时时间

  int socketfd_;  // socket文件句柄

  int epollfd_;  // epoll 实例文件描述符

  std::mutex mutex_;  //队列锁

  std::shared_ptr<std::thread> thread_;  //监听线程
};

END_TRANSFER_NAMESPACE
