//
// Created by zhangyongchang on 2019/12/13.
//

#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <chrono>
#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <unordered_map>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "strings/x_split.h"
#include "udp/udp_server_transfer.h"
#else
#include "pkg/iotransfer/udp/udp_server_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif
#include "log/log.h"

BEGIN_TRANSFER_NAMESPACE

namespace {

constexpr size_t kMaxUdpPacketSize = 65535;
constexpr size_t kSourcePrefixSize = 6;
constexpr size_t kMaxPendingPackets = 1000;

bool ParsePort(const std::string &text, uint16_t *port) {
  if (port == nullptr || text.empty()) {
    return false;
  }
  char *end = nullptr;
  long val = std::strtol(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0' || val < 0 || val > 65535) {
    return false;
  }
  *port = static_cast<uint16_t>(val);
  return true;
}

}  // namespace

UdpServerTransfer::UdpServerTransfer(uint16_t port, int timeout) {
  memset(addr_, 0, MAX_NAME);
  port_ = port;
  timeout_ = timeout;
  udp_socket_fd_ = -1;
  server_fd_ = -1;
  eventfd_ = -1;
  EnsureEventFd();
}

UdpServerTransfer::~UdpServerTransfer() { Close(); }

int UdpServerTransfer::EnsureEventFd() {
  if (eventfd_ != -1) {
    return 0;
  }
  eventfd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (eventfd_ == -1) {
    Error("UdpServerTransfer failed to create eventfd: {}", strerror(errno));
    return -1;
  }
  return 0;
}

int UdpServerTransfer::EnsureServerSocket() {
  if (server_fd_ != -1) {
    return 0;
  }

  server_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (server_fd_ == -1) {
    Error("UdpServerTransfer socket failed: {}", strerror(errno));
    return -1;
  }

  int reuse = 1;
  setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

  struct sockaddr_in server_addr;
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(port_);
  if (bind(server_fd_, reinterpret_cast<struct sockaddr *>(&server_addr),
           sizeof(server_addr)) < 0) {
    Error("UdpServerTransfer bind port:{} failed: {}", port_, strerror(errno));
    close(server_fd_);
    server_fd_ = -1;
    return -1;
  }

  return 0;
}

int UdpServerTransfer::Flush() {
  return EnsureServerSocket();
}

int UdpServerTransfer::Connect() { return EnsureServerSocket(); }

int UdpServerTransfer::Close() {
  if (udp_socket_fd_ != -1) {
    close(udp_socket_fd_);
    udp_socket_fd_ = -1;
  }

  if (server_fd_ != -1) {
    close(server_fd_);
    server_fd_ = -1;
  }

  if (eventfd_ != -1) {
    close(eventfd_);
    eventfd_ = -1;
  }

  {
    std::lock_guard<std::mutex> lock(pending_mutex_);
    pending_packets_.clear();
  }

  return 0;
}

int UdpServerTransfer::Send(const char *buf, size_t len) {
  if (len == 0) {
    if (EnsureEventFd() == 0) {
      uint64_t value = 1;
      ssize_t ret = write(eventfd_, &value, sizeof(value));
      if (ret != sizeof(value)) {
        Error("UdpServerTransfer failed to write eventfd: {}", strerror(errno));
      }
    }
    return 0;
  }

  if (buf == nullptr || len <= kSourcePrefixSize) {
    return -1;
  }

  const uint8_t *buf1 = reinterpret_cast<const uint8_t *>(buf);
  struct sockaddr_in remote_addr;
  memset(&remote_addr, 0, sizeof(remote_addr));
  remote_addr.sin_family = AF_INET;

  size_t payload_offset = kSourcePrefixSize;
  if (len >= 12 && strncmp(buf, "server", 6) == 0) {
    payload_offset = 12;
    remote_addr.sin_addr.s_addr =
        htonl((static_cast<uint32_t>(buf1[6]) << 24) |
              (static_cast<uint32_t>(buf1[7]) << 16) |
              (static_cast<uint32_t>(buf1[8]) << 8) |
              static_cast<uint32_t>(buf1[9]));
    remote_addr.sin_port =
        htons(static_cast<uint16_t>((buf1[10] << 8) | buf1[11]));
  } else {
    remote_addr.sin_addr.s_addr =
        htonl((static_cast<uint32_t>(buf1[0]) << 24) |
              (static_cast<uint32_t>(buf1[1]) << 16) |
              (static_cast<uint32_t>(buf1[2]) << 8) |
              static_cast<uint32_t>(buf1[3]));
    remote_addr.sin_port =
        htons(static_cast<uint16_t>((buf1[4] << 8) | buf1[5]));
  }

  if (EnsureServerSocket() != 0) {
    return -1;
  }

  return sendto(server_fd_, buf + payload_offset, len - payload_offset, 0,
                reinterpret_cast<struct sockaddr *>(&remote_addr),
                sizeof(remote_addr));
}

int UdpServerTransfer::SendWithParam(
    const std::vector<uint8_t>& buf,
    const std::map<std::string, std::string>& param) {
  auto ip = param.find("ip");
  if (ip == param.end() || ip->second.empty()) {
    return -1;
  }

  uint16_t port = 0;
  auto port_it = param.find("port");
  if (port_it == param.end() || !ParsePort(port_it->second, &port)) {
    return -1;
  }

  if (EnsureServerSocket() != 0) {
    return -1;
  }

  struct sockaddr_in remote_addr;
  memset(&remote_addr, 0, sizeof(remote_addr));
  remote_addr.sin_family = AF_INET;
  remote_addr.sin_port = htons(port);
  if (inet_pton(AF_INET, ip->second.c_str(), &remote_addr.sin_addr) != 1) {
    return -1;
  }

  return sendto(server_fd_, buf.data(), buf.size(), 0,
                reinterpret_cast<struct sockaddr *>(&remote_addr),
                sizeof(remote_addr));
}

int UdpServerTransfer::Recv(char *buf, size_t len) {
  return Recv(buf, len, timeout_);
}

bool UdpServerTransfer::DatagramMatches(
    const UdpDatagram &packet,
    const std::map<std::string, std::string> *param) const {
  if (param == nullptr) {
    return true;
  }

  auto ip = param->find("ip");
  if (ip != param->end() && !ip->second.empty() && packet.source_ip != ip->second) {
    return false;
  }

  auto port = param->find("source_port");
  if (port == param->end()) {
    port = param->find("remote_port");
  }
  if (port == param->end()) {
    port = param->find("src_port");
  }
  if (port != param->end() && !port->second.empty()) {
    uint16_t want_port = 0;
    if (!ParsePort(port->second, &want_port) || packet.source_port != want_port) {
      return false;
    }
  }

  return true;
}

bool UdpServerTransfer::PopPendingDatagram(
    UdpDatagram &packet,
    const std::map<std::string, std::string> *param) {
  std::lock_guard<std::mutex> lock(pending_mutex_);
  for (auto it = pending_packets_.begin(); it != pending_packets_.end(); ++it) {
    if (DatagramMatches(*it, param)) {
      packet = std::move(*it);
      pending_packets_.erase(it);
      return true;
    }
  }
  return false;
}

int UdpServerTransfer::RecvDatagram(UdpDatagram &packet, int tmo_ms) {
  if (EnsureServerSocket() != 0) {
    return -1;
  }
  EnsureEventFd();

  const int timeout = (tmo_ms < 0) ? timeout_ : tmo_ms;
  struct pollfd pfds[2];
  int nfds = 1;

  pfds[0].fd = server_fd_;
  pfds[0].events = POLLIN;
  pfds[0].revents = 0;

  if (eventfd_ != -1) {
    pfds[1].fd = eventfd_;
    pfds[1].events = POLLIN;
    pfds[1].revents = 0;
    nfds = 2;
  }

  int rc = poll(pfds, nfds, timeout);
  if (rc == 0) {
    errno = ETIME;
    return -1;
  }
  if (rc < 0) {
    return -1;
  }
  if (nfds == 2 && (pfds[1].revents & POLLIN)) {
    uint64_t value = 0;
    read(eventfd_, &value, sizeof(value));
    errno = EINTR;
    return -2;
  }
  if (pfds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
    return -3;
  }
  if (!(pfds[0].revents & POLLIN)) {
    return -1;
  }

  std::vector<uint8_t> recv_buf(kMaxUdpPacketSize);
  struct sockaddr_in client_addr;
  socklen_t socklen = sizeof(client_addr);
  int recv_l = recvfrom(server_fd_, recv_buf.data(), recv_buf.size(), 0,
                        reinterpret_cast<struct sockaddr *>(&client_addr),
                        &socklen);
  if (recv_l <= 0) {
    return recv_l;
  }

  packet.payload.assign(recv_buf.begin(), recv_buf.begin() + recv_l);
  char ip_buf[INET_ADDRSTRLEN] = {0};
  if (inet_ntop(AF_INET, &client_addr.sin_addr, ip_buf, sizeof(ip_buf)) != nullptr) {
    packet.source_ip = ip_buf;
  }
  packet.source_port = ntohs(client_addr.sin_port);
  return recv_l;
}

int UdpServerTransfer::CopyDatagramToBuffer(
    const UdpDatagram &packet, char *buf, size_t buf_len, bool with_source) const {
  const size_t prefix = with_source ? kSourcePrefixSize : 0;
  if (buf == nullptr || buf_len < packet.payload.size() + prefix) {
    return -1;
  }

  if (with_source) {
    struct in_addr addr;
    if (inet_pton(AF_INET, packet.source_ip.c_str(), &addr) != 1) {
      return -1;
    }
    const uint32_t ip_host = ntohl(addr.s_addr);
    buf[0] = static_cast<char>((ip_host >> 24) & 0xff);
    buf[1] = static_cast<char>((ip_host >> 16) & 0xff);
    buf[2] = static_cast<char>((ip_host >> 8) & 0xff);
    buf[3] = static_cast<char>(ip_host & 0xff);
    buf[4] = static_cast<char>((packet.source_port >> 8) & 0xff);
    buf[5] = static_cast<char>(packet.source_port & 0xff);
  }

  if (!packet.payload.empty()) {
    std::memcpy(buf + prefix, packet.payload.data(), packet.payload.size());
  }
  return static_cast<int>(packet.payload.size() + prefix);
}

int UdpServerTransfer::CopyDatagramToVector(
    const UdpDatagram &packet, std::vector<uint8_t> &buf, bool with_source) const {
  const size_t prefix = with_source ? kSourcePrefixSize : 0;
  buf.assign(prefix + packet.payload.size(), 0);
  int ret = CopyDatagramToBuffer(packet, reinterpret_cast<char *>(buf.data()),
                                 buf.size(), with_source);
  if (ret < 0) {
    buf.clear();
  }
  return ret;
}

int UdpServerTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) {
  if (buf == nullptr) {
    if (EnsureEventFd() != 0 || eventfd_ == -1 || tmo_ms <= 0) {
      return 0;
    }
    struct pollfd pfd;
    pfd.fd = eventfd_;
    pfd.events = POLLIN;
    pfd.revents = 0;
    int rc = poll(&pfd, 1, tmo_ms);
    if (rc > 0 && (pfd.revents & POLLIN)) {
      uint64_t value = 0;
      read(eventfd_, &value, sizeof(value));
    }
    return rc;
  }

  UdpDatagram packet;
  if (PopPendingDatagram(packet, nullptr)) {
    return CopyDatagramToBuffer(packet, buf, buf_len, false);
  }

  int ret = RecvDatagram(packet, tmo_ms);
  if (ret <= 0) {
    return ret;
  }
  return CopyDatagramToBuffer(packet, buf, buf_len, false);
}

int UdpServerTransfer::RecvWithParam(
    std::vector<uint8_t>& buf,
    const std::map<std::string, std::string>& param,
    int tmo_ms) {
  const bool with_source =
      (param.find("with_source") != param.end() &&
       (param.at("with_source") == "1" || param.at("with_source") == "true"));

  UdpDatagram packet;
  if (PopPendingDatagram(packet, &param)) {
    return CopyDatagramToVector(packet, buf, with_source);
  }

  const int timeout = (tmo_ms <= 0) ? timeout_ : tmo_ms;
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::milliseconds(timeout);
  for (;;) {
    int wait_ms = timeout;
    if (timeout > 0) {
      const auto now = std::chrono::steady_clock::now();
      if (now >= deadline) {
        return 0;
      }
      wait_ms = static_cast<int>(
          std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now)
              .count());
      if (wait_ms <= 0) {
        return 0;
      }
    }

    int ret = RecvDatagram(packet, wait_ms);
    if (ret <= 0) {
      return ret;
    }
    if (DatagramMatches(packet, &param)) {
      return CopyDatagramToVector(packet, buf, with_source);
    }

    std::lock_guard<std::mutex> lock(pending_mutex_);
    if (pending_packets_.size() >= kMaxPendingPackets) {
      pending_packets_.pop_front();
    }
    pending_packets_.push_back(std::move(packet));
  }
}

void UdpServerTransfer::Reset(const std::string &param) {
  if ("cancel" == param || "active" == param) {
    return;
  }

  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  uint16_t new_port = 0;
  if (ParsePort(maps["port"], &new_port)) {
    port_ = new_port;
  }
  if (!maps["timeout"].empty()) {
    timeout_ = atoi(maps["timeout"].c_str());
  }
}

bool UdpServerTransfer::IsConnected() { return server_fd_ != -1; }

END_TRANSFER_NAMESPACE
