#include "modbus_tcp_client.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <utility>

#include "pkg/util/log/log.h"

namespace {

bool SetNonBlock(int fd, bool nonBlock) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0) return false;
  if (nonBlock) {
    flags |= O_NONBLOCK;
  } else {
    flags &= ~O_NONBLOCK;
  }
  return fcntl(fd, F_SETFL, flags) == 0;
}

bool WaitFd(int fd, bool write, int timeoutMs) {
  fd_set fds;
  FD_ZERO(&fds);
  FD_SET(fd, &fds);
  timeval tv;
  tv.tv_sec = timeoutMs / 1000;
  tv.tv_usec = (timeoutMs % 1000) * 1000;
  int ret = select(fd + 1, write ? nullptr : &fds, write ? &fds : nullptr, nullptr, &tv);
  return ret > 0 && FD_ISSET(fd, &fds);
}

bool SendAll(int fd, const uint8_t* data, size_t len, int timeoutMs) {
  size_t sent = 0;
  while (sent < len) {
    if (!WaitFd(fd, true, timeoutMs)) return false;
#ifdef MSG_NOSIGNAL
    ssize_t n = send(fd, data + sent, len - sent, MSG_NOSIGNAL);
#else
    ssize_t n = send(fd, data + sent, len - sent, 0);
#endif
    if (n <= 0) {
      if (errno == EINTR) continue;
      return false;
    }
    sent += static_cast<size_t>(n);
  }
  return true;
}

bool RecvAll(int fd, uint8_t* data, size_t len, int timeoutMs) {
  size_t received = 0;
  while (received < len) {
    if (!WaitFd(fd, false, timeoutMs)) return false;
    ssize_t n = recv(fd, data + received, len - received, 0);
    if (n <= 0) {
      if (errno == EINTR) continue;
      return false;
    }
    received += static_cast<size_t>(n);
  }
  return true;
}

uint16_t ReadU16(const uint8_t* data) {
  return static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
}

void WriteU16(uint8_t* data, uint16_t value) {
  data[0] = static_cast<uint8_t>((value >> 8) & 0xff);
  data[1] = static_cast<uint8_t>(value & 0xff);
}

}  // namespace

ModbusTcpClient::ModbusTcpClient(std::string ip, int port, int slaveAddr, int timeoutMs)
    : ip_(std::move(ip)), port_(port), slaveAddr_(slaveAddr), timeoutMs_(timeoutMs) {}

bool ModbusTcpClient::Connect() {
  Disconnect();
  sockFd_ = socket(AF_INET, SOCK_STREAM, 0);
  if (sockFd_ < 0) {
    Error("modbus tcp create socket failed: {}", strerror(errno));
    return false;
  }

  sockaddr_in addr;
  std::memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port_));
  if (inet_pton(AF_INET, ip_.c_str(), &addr.sin_addr) <= 0) {
    Error("modbus tcp invalid ip {}", ip_);
    Disconnect();
    return false;
  }

  if (!SetNonBlock(sockFd_, true)) {
    Disconnect();
    return false;
  }

  int ret = connect(sockFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
  if (ret < 0 && errno != EINPROGRESS) {
    Error("modbus tcp connect {}:{} failed: {}", ip_, port_, strerror(errno));
    Disconnect();
    return false;
  }
  if (ret < 0 && !WaitFd(sockFd_, true, timeoutMs_)) {
    Error("modbus tcp connect {}:{} timeout", ip_, port_);
    Disconnect();
    return false;
  }

  int err = 0;
  socklen_t len = sizeof(err);
  if (getsockopt(sockFd_, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0) {
    Error("modbus tcp connect {}:{} failed: {}", ip_, port_, strerror(err));
    Disconnect();
    return false;
  }

  SetNonBlock(sockFd_, false);
  timeval tv;
  tv.tv_sec = timeoutMs_ / 1000;
  tv.tv_usec = (timeoutMs_ % 1000) * 1000;
  setsockopt(sockFd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(sockFd_, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
  return true;
}

void ModbusTcpClient::Disconnect() {
  if (sockFd_ >= 0) {
    close(sockFd_);
    sockFd_ = -1;
  }
}

bool ModbusTcpClient::ReadHoldingRegisters(uint16_t regBegin, uint16_t regCount,
                                           std::vector<uint16_t>& values) {
  values.clear();
  if (regCount == 0 || regCount > 125) return false;
  if (!Connect()) return false;

  static std::atomic<uint16_t> transactionId{1};
  uint16_t tx = transactionId.fetch_add(1);
  uint8_t request[12] = {0};
  WriteU16(request, tx);
  WriteU16(request + 2, 0);
  WriteU16(request + 4, 6);
  request[6] = static_cast<uint8_t>(slaveAddr_ & 0xff);
  request[7] = 0x03;
  WriteU16(request + 8, regBegin);
  WriteU16(request + 10, regCount);

  if (!SendAll(sockFd_, request, sizeof(request), timeoutMs_)) {
    Error("modbus tcp send request to {}:{} failed", ip_, port_);
    Disconnect();
    return false;
  }

  uint8_t header[7] = {0};
  if (!RecvAll(sockFd_, header, sizeof(header), timeoutMs_)) {
    Error("modbus tcp recv mbap from {}:{} failed", ip_, port_);
    Disconnect();
    return false;
  }

  uint16_t respTx = ReadU16(header);
  uint16_t protocol = ReadU16(header + 2);
  uint16_t length = ReadU16(header + 4);
  uint8_t unitId = header[6];
  if (respTx != tx || protocol != 0 || length < 3 || unitId != static_cast<uint8_t>(slaveAddr_ & 0xff)) {
    Error("modbus tcp invalid response from {}:{}", ip_, port_);
    Disconnect();
    return false;
  }

  std::vector<uint8_t> payload(length - 1);
  if (!RecvAll(sockFd_, payload.data(), payload.size(), timeoutMs_)) {
    Error("modbus tcp recv payload from {}:{} failed", ip_, port_);
    Disconnect();
    return false;
  }
  Disconnect();

  if (payload.empty()) return false;
  if ((payload[0] & 0x80) != 0) {
    uint8_t exceptionCode = payload.size() > 1 ? payload[1] : 0;
    Error("modbus tcp exception response func {} code {}", payload[0], exceptionCode);
    return false;
  }
  if (payload.size() < 2 || payload[0] != 0x03) {
    Error("modbus tcp unexpected function code {}", payload.empty() ? 0 : payload[0]);
    return false;
  }
  uint8_t byteCount = payload[1];
  if (byteCount != regCount * 2 || payload.size() < static_cast<size_t>(2 + byteCount)) {
    Error("modbus tcp invalid register byte count {}", byteCount);
    return false;
  }

  values.reserve(regCount);
  for (uint16_t i = 0; i < regCount; i++) {
    values.push_back(ReadU16(payload.data() + 2 + i * 2));
  }
  return true;
}
