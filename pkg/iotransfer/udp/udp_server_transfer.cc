//
// Created by zhangyongchang on 2019/12/13.
//

#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <iostream>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "strings/x_split.h"
#include "udp/udp_server_transfer.h"
#else
#include "pkg/iotransfer/udp/udp_server_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE
UdpServerTransfer::UdpServerTransfer(uint16_t port, int timeout) {
  memset(addr_, 0, MAX_NAME);
  port_ = port;
  timeout_ = timeout;
  udp_socket_fd_ = -1;
  server_fd_ = -1;
}

UdpServerTransfer::~UdpServerTransfer() { Close(); }

int UdpServerTransfer::Flush() {
  char buf[1024];
  int len;
  int timeout_ = 0;
  fd_set rfds, wfds;
  struct timeval tv_sleep;
  struct sockaddr_in client_addr;
  socklen_t socklen;
  socklen = sizeof(client_addr);
  tv_sleep.tv_sec = timeout_ / 1000;
  tv_sleep.tv_usec = timeout_ % 1000;

  FD_ZERO(&rfds);
  FD_ZERO(&wfds);
  FD_SET(udp_socket_fd_, &rfds);
  if (select(udp_socket_fd_ + 1, &rfds, &wfds, nullptr, &tv_sleep) == -1) {
    return -1;
  }
  if (FD_ISSET(udp_socket_fd_, &rfds)) {
    int ret_recv = recvfrom(udp_socket_fd_, buf, len, 0, (struct sockaddr *)&client_addr, &socklen);
    while (ret_recv > 0) {
      ret_recv = recvfrom(udp_socket_fd_, buf, len, 0, (struct sockaddr *)&client_addr, &socklen);
    }
  }

  return 0;
}

int UdpServerTransfer::Connect() {
  if (udp_socket_fd_ != -1) {
    return 0;
  }
  udp_socket_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (udp_socket_fd_ == -1) {
    return -1;
  }

  return 0;
}

int UdpServerTransfer::Close() {
  if (udp_socket_fd_ != -1) {
    close(udp_socket_fd_);
    udp_socket_fd_ = -1;
  }

  if (server_fd_ != -1) {
    close(server_fd_);
    server_fd_ = -1;
  }

  return 0;
}

int UdpServerTransfer::Send(const char *buf, size_t len) {
  //从buf中获取addr port
  uint8_t *buf1 = (uint8_t *)buf;

  struct sockaddr_in remote_addr;
  socklen_t socklen = sizeof(remote_addr);
  remote_addr.sin_family = AF_INET;
  // buf->port

  //部分类型trap信息也需要回复，因此如果是trap调用send，在buf最前面填充 6个0
  if (0 == strncmp(buf, "server", 6)) {
    if (-1 != server_fd_) {
      remote_addr.sin_addr.s_addr = (in_addr_t)((buf1[6] << 24) | (buf1[7] << 16) | (buf1[8] << 8) | (buf1[9]));
      remote_addr.sin_port = htons((uint16_t)(buf1[10] << 8) | (buf1[11]));
      return sendto(server_fd_, buf + 12, len - 12, 0, (struct sockaddr *)&remote_addr, socklen);
    } else {
      return -1002;
    }
  } else {
    remote_addr.sin_addr.s_addr = (in_addr_t)((buf1[0] << 24) | (buf1[1] << 16) | (buf1[2] << 8) | (buf1[3]));
    remote_addr.sin_port = htons((uint16_t)(buf1[4] << 8) | (buf1[5]));
    return sendto(udp_socket_fd_, buf + 6, len - 6, 0, (struct sockaddr *)&remote_addr, socklen);
  }
}

int UdpServerTransfer::Recv(char *buf, size_t len) {
  fd_set rfds, wfds;
  struct timeval tv_sleep;
  struct sockaddr_in client_addr;
  socklen_t socklen;
  socklen = sizeof(client_addr);
  tv_sleep.tv_sec = timeout_ / 1000;
  tv_sleep.tv_usec = timeout_ % 1000;

  FD_ZERO(&rfds);
  FD_ZERO(&wfds);
  FD_SET(udp_socket_fd_, &rfds);
  if (select(udp_socket_fd_ + 1, &rfds, &wfds, nullptr, &tv_sleep) == -1) {
    return -1;
  }
  if (FD_ISSET(udp_socket_fd_, &rfds)) {
    return recvfrom(udp_socket_fd_, buf, len, 0, (struct sockaddr *)&client_addr, &socklen);
  }

  return -1;
}

int UdpServerTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) {
  fd_set rfds, wfds;

  struct timeval tv_sleep;
  struct sockaddr_in client_addr;
  socklen_t socklen;
  socklen = sizeof(client_addr);
  int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
  tv_sleep.tv_sec = tmo_effect / 1000;
  tv_sleep.tv_usec = tmo_effect % 1000;

  FD_ZERO(&rfds);
  FD_ZERO(&wfds);
  if (0 == strncmp(buf, "server", 6)) {
    //判断server socket是否创建并绑定端口
    if (-1 == server_fd_) {
      server_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
      if (server_fd_ == -1) {
        return -1000;
      }

      struct sockaddr_in server_addr_;
      memset(&server_addr_, 0, sizeof(server_addr_));
      server_addr_.sin_family = AF_INET;
      server_addr_.sin_addr.s_addr = INADDR_ANY;
      server_addr_.sin_port = htons(port_);
      if (bind(server_fd_, (const struct sockaddr *)&server_addr_, sizeof(server_addr_)) < 0) {
        std::cout << "bind error port:" << port_ << std::endl;
        return -1001;
      }
    }

    FD_SET(server_fd_, &rfds);
    int s_ret = select(server_fd_ + 1, &rfds, &wfds, nullptr, &tv_sleep);
    // select error
    if (s_ret == -1) {
      return -1;
    }
    //超时
    if (0 == s_ret) {
      return -2;
    }

    if (FD_ISSET(server_fd_, &rfds)) {
      int recv_l = recvfrom(server_fd_, buf + 6, buf_len - 6, 0, (struct sockaddr *)&client_addr, &socklen);
      //返回数据包来源
      uint32_t c_ip = client_addr.sin_addr.s_addr;
      buf[0] = (c_ip >> 24) & 0xff;
      buf[1] = (c_ip >> 16) & 0xff;
      buf[2] = (c_ip >> 8) & 0xff;
      buf[3] = (c_ip >> 0) & 0xff;
      uint16_t c_port = ntohs(client_addr.sin_port);
      buf[4] = (c_port >> 8) & 0xff;
      buf[5] = (c_port >> 0) & 0xff;

      return recv_l + 6;
    }
  } else {
    FD_SET(udp_socket_fd_, &rfds);
    int s_ret = select(udp_socket_fd_ + 1, &rfds, &wfds, nullptr, &tv_sleep);
    // select error
    if (s_ret == -1) {
      return -1;
    }
    //超时
    if (0 == s_ret) {
      return -2;
    }
    if (FD_ISSET(udp_socket_fd_, &rfds)) {
      return recvfrom(udp_socket_fd_, buf, buf_len, 0, (struct sockaddr *)&client_addr, &socklen);
    }
  }

  return -1;
}

void UdpServerTransfer::Reset(const std::string &param) {
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  port_ = atoi(maps["port"].c_str());
  timeout_ = atoi(maps["timeout"].c_str());
}

bool UdpServerTransfer::IsConnected() { return udp_socket_fd_ != -1; }

END_TRANSFER_NAMESPACE