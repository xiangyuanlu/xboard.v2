/*
 * @Description: tcp transfer 实现
 * @Author: your name
 * @Date: 2019-05-27 17:44:53
 * @LastEditTime: 2019-06-12 17:07:49
 * @LastEditors: Please set LastEditors
 */

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

#include "log/log.h"
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "macro.h"
#include "strings/x_split.h"
#include "tcp/tcp_server_transfer.h"
#else
#include "pkg/iotransfer/macro.h"
#include "pkg/iotransfer/tcp/tcp_server_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE
TcpServerTransfer::TcpServerTransfer(uint16_t port, int timeout) : port_(port), timeout_(timeout), socketfd_(-1), epollfd_(-1) {}

TcpServerTransfer::~TcpServerTransfer() {
  close(socketfd_);
  socketfd_ = -1;
}

int TcpServerTransfer::Connect() { return 0; }

bool TcpServerTransfer::IsConnected() { return socketfd_ != -1; }

int TcpServerTransfer::SetSockets() { return 0; }

int TcpServerTransfer::Close() {
  if (socketfd_ != -1) {
    close(socketfd_);
  }
  socketfd_ = -1;
  return 0;
}

int TcpServerTransfer::Send(const char* buf, size_t len) {
  if (!isConnectd()) {
    return -1;
  }

  return 0;
}

int TcpServerTransfer::Flush() {
  if (!isConnectd()) {
    return -1;
  }

  return 0;
}

int TcpServerTransfer::Recv(char* buf, size_t len) {
  if (!isConnectd()) {
    return -1;
  }

  return 0;
}

int TcpServerTransfer::Recv(char* buf, size_t buf_len, int tmo_ms) {
  if (!isConnectd()) {
    return -1;
  }

  return 0;
}
void TcpServerTransfer::Reset(const std::string& param) { return; }
void TcpServerTransfer::Destroy() { return; }
bool TcpServerTransfer::isConnectd() {
  if (socketfd_ == -1) {
    if (Connect() == 0) {
      return true;
    }
    return false;
  }
  return true;
}
END_TRANSFER_NAMESPACE
