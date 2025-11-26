//
// Created by zhangyongchang on 2019/12/13.
//

#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "strings/x_split.h"
#include "udp/udp_transfer.h"
#else
#include "pkg/iotransfer/udp/udp_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE
UdpTransfer::UdpTransfer(const char *addr, uint16_t port, int timeout) {
  memset(addr_, 0, MAX_NAME);
  snprintf(addr_, MAX_NAME, "%s", addr);
  port_ = port;
  timeout_ = timeout;
  udp_socket_fd_ = -1;
}

UdpTransfer::~UdpTransfer() { Close(); }

int UdpTransfer::Flush() {
  if (!IsConnected()) {
    Connect();
  }
  char buf[1024];
  int len = 1024;
  struct sockaddr_in client_addr;
  socklen_t socklen = sizeof(client_addr);
  int ret_recv = recvfrom(udp_socket_fd_, buf, len, MSG_DONTWAIT, (struct sockaddr *)&client_addr, &socklen);
  while (ret_recv > 0) {
    ret_recv = recvfrom(udp_socket_fd_, buf, len, MSG_DONTWAIT, (struct sockaddr *)&client_addr, &socklen);
  }
  return 0;
}

int UdpTransfer::Connect() {
  if (udp_socket_fd_ != -1) {
    return 0;
  }
  udp_socket_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (udp_socket_fd_ == -1) {
    return -1;
  }
  return 0;
}

int UdpTransfer::Close() {
  if (udp_socket_fd_ != -1) {
    close(udp_socket_fd_);
    udp_socket_fd_ = -1;
  }
  return 0;
}

int UdpTransfer::Send(const char *buf, size_t len) {
  if(0 == len){
    return 0;
  }
  struct sockaddr_in server_addr;
  socklen_t socklen;

  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = inet_addr(addr_);
  server_addr.sin_port = htons(port_);

  socklen = sizeof(server_addr);

  return sendto(udp_socket_fd_, buf, len, 0, (struct sockaddr *)&server_addr, socklen);
}

int UdpTransfer::Recv(char *buf, size_t len) {
  struct sockaddr_in client_addr;
  socklen_t socklen;
  socklen = sizeof(client_addr);

  struct pollfd pfd;
  pfd.fd = udp_socket_fd_;
  pfd.events = POLLIN;

  int pollVal = poll(&pfd, 1, timeout_);
  if (pollVal == -1) {
    return -1;
  }
  if (pollVal) {
    if (pfd.revents & POLLIN) {
      return recvfrom(udp_socket_fd_, buf, len, 0, (struct sockaddr *)&client_addr, &socklen);
    }
  }

  return -1;
}

int UdpTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) {
  struct sockaddr_in client_addr;
  socklen_t socklen;
  socklen = sizeof(client_addr);

  int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;

  struct pollfd pfd;
  pfd.fd = udp_socket_fd_;
  pfd.events = POLLIN;

  int pollVal = poll(&pfd, 1, tmo_effect);
  if (pollVal == -1) {
    return -1;
  }
  //超时
  if (pollVal == 0) {
    return -2;
  }
  if (pollVal) {
    if (pfd.revents & POLLIN) {
      return recvfrom(udp_socket_fd_, buf, buf_len, 0, (struct sockaddr *)&client_addr, &socklen);
    }
  }

  return -1;
}

void UdpTransfer::Reset(const std::string &param) {
  if("cancel" == param || "active" == param){
    return;
  }
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  memset(addr_, 0, MAX_NAME);
  snprintf(addr_, MAX_NAME, "%s", maps["ip"].c_str());
  port_ = atoi(maps["port"].c_str());
  timeout_ = atoi(maps["timeout"].c_str());
}

bool UdpTransfer::IsConnected() { return udp_socket_fd_ != -1; }

END_TRANSFER_NAMESPACE
