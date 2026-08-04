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

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "strings/x_split.h"
#include "udp/lua_udp_server_transfer.h"
#else
#include "pkg/iotransfer/udp/lua_udp_server_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif
#include "log/log.h"

BEGIN_TRANSFER_NAMESPACE

namespace {

constexpr size_t kMaxUdpPacketSize = 65535;
constexpr size_t kSourcePrefixSize = 6;
constexpr size_t kDefaultQueueDepth = 1000;
constexpr size_t kMaxQueueDepth = 100000;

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

size_t ParseQueueDepth(const std::string &text, size_t fallback) {
  if (text.empty()) {
    return fallback;
  }
  char *end = nullptr;
  unsigned long val = std::strtoul(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0' || val == 0) {
    return fallback;
  }
  return std::min<size_t>(val, kMaxQueueDepth);
}

class UdpSharedListener;

}  // namespace

class LuaUdpServerSubscription
    : public std::enable_shared_from_this<LuaUdpServerSubscription> {
 public:
  LuaUdpServerSubscription(std::string source_ip, uint16_t source_port,
                        size_t queue_depth)
      : source_ip_(std::move(source_ip)),
        source_port_(source_port),
        queue_depth_(queue_depth == 0 ? kDefaultQueueDepth : queue_depth) {}

  ~LuaUdpServerSubscription() { Close(); }

  void Attach(const std::shared_ptr<UdpSharedListener> &listener, uint64_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    listener_ = listener;
    id_ = id;
  }

  bool RouteMatches(const LuaUdpServerDatagram &packet) const {
    if (!source_ip_.empty() && source_ip_ != packet.source_ip) {
      return false;
    }
    return source_port_ == 0 || source_port_ == packet.source_port;
  }

  int Specificity() const {
    return (source_ip_.empty() ? 0 : 2) + (source_port_ == 0 ? 0 : 1);
  }

  std::string RouteDescription() const {
    return (source_ip_.empty() ? "*" : source_ip_) +
           (source_port_ == 0 ? "" : ":" + std::to_string(source_port_));
  }

  void Push(LuaUdpServerDatagram packet) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (closed_) {
        return;
      }
      last_source_ip_ = packet.source_ip;
      last_source_port_ = packet.source_port;
      if (packets_.size() >= queue_depth_) {
        packets_.pop_front();
        ++dropped_packets_;
      }
      packets_.push_back(std::move(packet));
    }
    condition_.notify_one();
  }

  bool LastRemoteAddress(struct sockaddr_in *remote_addr) const {
    if (remote_addr == nullptr) {
      return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (last_source_ip_.empty() || last_source_port_ == 0) {
      return false;
    }

    memset(remote_addr, 0, sizeof(*remote_addr));
    remote_addr->sin_family = AF_INET;
    remote_addr->sin_port = htons(last_source_port_);
    return inet_pton(AF_INET, last_source_ip_.c_str(),
                     &remote_addr->sin_addr) == 1;
  }

  int Pop(LuaUdpServerDatagram &packet,
          const std::map<std::string, std::string> *param, int timeout_ms) {
    const auto matches = [&](const LuaUdpServerDatagram &candidate) {
      if (param == nullptr) {
        return true;
      }

      auto ip = param->find("ip");
      if (ip != param->end() && !ip->second.empty() &&
          candidate.source_ip != ip->second) {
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
        uint16_t expected_port = 0;
        if (!ParsePort(port->second, &expected_port) ||
            candidate.source_port != expected_port) {
          return false;
        }
      }
      return true;
    };

    const auto find_packet = [&]() {
      return std::find_if(packets_.begin(), packets_.end(), matches);
    };

    std::unique_lock<std::mutex> lock(mutex_);
    auto packet_it = find_packet();
    if (timeout_ms < 0) {
      condition_.wait(lock, [&]() {
        packet_it = find_packet();
        return closed_ || packet_it != packets_.end();
      });
    } else {
      const auto deadline = std::chrono::steady_clock::now() +
                            std::chrono::milliseconds(timeout_ms);
      condition_.wait_until(lock, deadline, [&]() {
        packet_it = find_packet();
        return closed_ || packet_it != packets_.end();
      });
    }

    if (packet_it != packets_.end()) {
      packet = std::move(*packet_it);
      packets_.erase(packet_it);
      return static_cast<int>(packet.payload.size());
    }
    return closed_ ? -2 : 0;
  }

  int WaitForClose(int timeout_ms) {
    if (timeout_ms <= 0) {
      return 0;
    }
    std::unique_lock<std::mutex> lock(mutex_);
    return condition_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
                               [&]() { return closed_; })
               ? 1
               : 0;
  }

  void Close();

  bool IsClosed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return closed_;
  }

  std::shared_ptr<UdpSharedListener> Listener() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return listener_;
  }

 private:
  std::string source_ip_;
  uint16_t source_port_{0};
  size_t queue_depth_{kDefaultQueueDepth};

  mutable std::mutex mutex_;
  std::condition_variable condition_;
  std::deque<LuaUdpServerDatagram> packets_;
  uint64_t dropped_packets_{0};
  std::string last_source_ip_;
  uint16_t last_source_port_{0};
  bool closed_{false};
  uint64_t id_{0};
  std::shared_ptr<UdpSharedListener> listener_;
};

namespace {

class UdpSharedListener {
 public:
  explicit UdpSharedListener(uint16_t port) : port_(port) {}

  ~UdpSharedListener() { Stop(); }

  uint64_t Register(
      const std::shared_ptr<LuaUdpServerSubscription> &subscription) {
    std::lock_guard<std::mutex> lock(routes_mutex_);
    const uint64_t id = next_route_id_++;
    routes_[id] = subscription;
    Info("UdpSharedListener port:{} register route:{} id:{}", port_,
         subscription->RouteDescription(), id);
    return id;
  }

  void Unregister(uint64_t id) {
    std::lock_guard<std::mutex> lock(routes_mutex_);
    routes_.erase(id);
  }

  int EnsureStarted() {
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (started_) {
      return 0;
    }

    server_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_fd_ == -1) {
      Error("UdpSharedListener socket failed port:{} error:{}", port_,
            strerror(errno));
      return -1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(port_);
    if (bind(server_fd_, reinterpret_cast<struct sockaddr *>(&server_addr),
             sizeof(server_addr)) < 0) {
      Error("UdpSharedListener bind port:{} failed:{}", port_,
            strerror(errno));
      close(server_fd_);
      server_fd_ = -1;
      return -1;
    }

    event_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (event_fd_ == -1) {
      Error("UdpSharedListener eventfd port:{} failed:{}", port_,
            strerror(errno));
      close(server_fd_);
      server_fd_ = -1;
      return -1;
    }

    stopping_.store(false);
    try {
      receive_thread_ = std::thread(&UdpSharedListener::ReceiveLoop, this);
    } catch (const std::exception &e) {
      Error("UdpSharedListener start thread port:{} failed:{}", port_,
            e.what());
      close(event_fd_);
      close(server_fd_);
      event_fd_ = -1;
      server_fd_ = -1;
      return -1;
    }
    started_ = true;
    Info("UdpSharedListener started port:{}", port_);
    return 0;
  }

  int SendTo(const uint8_t *buf, size_t len,
             const struct sockaddr_in &remote_addr) {
    if (EnsureStarted() != 0) {
      return -1;
    }
    std::lock_guard<std::mutex> lock(start_mutex_);
    if (!started_ || server_fd_ == -1) {
      return -1;
    }
    const int sent =
        sendto(server_fd_, buf, len, 0,
               reinterpret_cast<const struct sockaddr *>(&remote_addr),
               sizeof(remote_addr));
    if (sent < 0 || static_cast<size_t>(sent) != len) {
      char ip_buffer[INET_ADDRSTRLEN] = {0};
      inet_ntop(AF_INET, &remote_addr.sin_addr, ip_buffer,
                sizeof(ip_buffer));
      Error("UdpSharedListener send port:{} to {}:{} size:{} failed:{}",
            port_, ip_buffer, ntohs(remote_addr.sin_port), len,
            sent < 0 ? strerror(errno) : "partial datagram");
    }
    return sent;
  }

  bool IsStarted() const {
    std::lock_guard<std::mutex> lock(start_mutex_);
    return started_;
  }

 private:
  void Stop() {
    {
      std::lock_guard<std::mutex> lock(start_mutex_);
      if (!started_) {
        return;
      }
      stopping_.store(true);
      if (event_fd_ != -1) {
        uint64_t value = 1;
        ssize_t ret = write(event_fd_, &value, sizeof(value));
        if (ret != static_cast<ssize_t>(sizeof(value)) && errno != EAGAIN) {
          Error("UdpSharedListener wake port:{} failed:{}", port_,
                strerror(errno));
        }
      }
    }

    if (receive_thread_.joinable()) {
      receive_thread_.join();
    }

    std::lock_guard<std::mutex> lock(start_mutex_);
    if (server_fd_ != -1) {
      close(server_fd_);
      server_fd_ = -1;
    }
    if (event_fd_ != -1) {
      close(event_fd_);
      event_fd_ = -1;
    }
    started_ = false;
    Info("UdpSharedListener stopped port:{}", port_);
  }

  void ReceiveLoop() {
    std::vector<uint8_t> buffer(kMaxUdpPacketSize);
    while (!stopping_.load()) {
      struct pollfd poll_fds[2];
      poll_fds[0].fd = server_fd_;
      poll_fds[0].events = POLLIN;
      poll_fds[0].revents = 0;
      poll_fds[1].fd = event_fd_;
      poll_fds[1].events = POLLIN;
      poll_fds[1].revents = 0;

      int ret = poll(poll_fds, 2, -1);
      if (ret < 0) {
        if (errno == EINTR) {
          continue;
        }
        Error("UdpSharedListener poll port:{} failed:{}", port_,
              strerror(errno));
        break;
      }
      if (poll_fds[1].revents & POLLIN) {
        uint64_t value = 0;
        const ssize_t read_size = read(event_fd_, &value, sizeof(value));
        if (read_size < 0 && errno != EAGAIN) {
          Error("UdpSharedListener read eventfd port:{} failed:{}", port_,
                strerror(errno));
        }
        break;
      }
      if (poll_fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
        Error("UdpSharedListener socket event port:{} revents:{}", port_,
              poll_fds[0].revents);
        break;
      }
      if (!(poll_fds[0].revents & POLLIN)) {
        continue;
      }

      struct sockaddr_in client_addr;
      socklen_t address_len = sizeof(client_addr);
      int received =
          recvfrom(server_fd_, buffer.data(), buffer.size(), 0,
                   reinterpret_cast<struct sockaddr *>(&client_addr),
                   &address_len);
      if (received <= 0) {
        if (received < 0 && errno != EINTR) {
          Error("UdpSharedListener recv port:{} failed:{}", port_,
                strerror(errno));
        }
        continue;
      }

      LuaUdpServerDatagram packet;
      packet.payload.assign(buffer.begin(), buffer.begin() + received);
      char ip_buffer[INET_ADDRSTRLEN] = {0};
      if (inet_ntop(AF_INET, &client_addr.sin_addr, ip_buffer,
                    sizeof(ip_buffer)) != nullptr) {
        packet.source_ip = ip_buffer;
      }
      packet.source_port = ntohs(client_addr.sin_port);
      Dispatch(std::move(packet));
    }
  }

  void Dispatch(LuaUdpServerDatagram packet) {
    std::vector<std::shared_ptr<LuaUdpServerSubscription>> targets;
    int best_specificity = -1;
    {
      std::lock_guard<std::mutex> lock(routes_mutex_);
      for (auto it = routes_.begin(); it != routes_.end();) {
        auto subscription = it->second.lock();
        if (subscription == nullptr || subscription->IsClosed()) {
          it = routes_.erase(it);
          continue;
        }
        ++it;

        if (!subscription->RouteMatches(packet)) {
          continue;
        }
        const int specificity = subscription->Specificity();
        if (specificity > best_specificity) {
          targets.clear();
          best_specificity = specificity;
        }
        if (specificity == best_specificity) {
          targets.push_back(std::move(subscription));
        }
      }
    }

    for (size_t i = 0; i < targets.size(); ++i) {
      if (i + 1 == targets.size()) {
        targets[i]->Push(std::move(packet));
      } else {
        targets[i]->Push(packet);
      }
    }
  }

  uint16_t port_{0};
  mutable std::mutex start_mutex_;
  bool started_{false};
  std::atomic<bool> stopping_{false};
  int server_fd_{-1};
  int event_fd_{-1};
  std::thread receive_thread_;

  std::mutex routes_mutex_;
  uint64_t next_route_id_{1};
  std::map<uint64_t, std::weak_ptr<LuaUdpServerSubscription>> routes_;
};

class UdpListenerRegistry {
 public:
  static UdpListenerRegistry &Instance() {
    static UdpListenerRegistry registry;
    return registry;
  }

  std::shared_ptr<UdpSharedListener> Acquire(uint16_t port) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto listener = listeners_[port].lock();
    if (listener == nullptr) {
      listener = std::make_shared<UdpSharedListener>(port);
      listeners_[port] = listener;
    }
    return listener;
  }

 private:
  std::mutex mutex_;
  std::unordered_map<uint16_t, std::weak_ptr<UdpSharedListener>> listeners_;
};

}  // namespace

void LuaUdpServerSubscription::Close() {
  std::shared_ptr<UdpSharedListener> listener;
  uint64_t id = 0;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (closed_) {
      return;
    }
    closed_ = true;
    packets_.clear();
    listener = listener_;
    id = id_;
    listener_.reset();
  }
  condition_.notify_all();
  if (listener != nullptr && id != 0) {
    listener->Unregister(id);
  }
}

LuaUdpServerTransfer::LuaUdpServerTransfer(uint16_t port, int timeout,
                                     const std::string &source_ip,
                                     uint16_t source_port,
                                     size_t queue_depth)
    : port_(port),
      timeout_(timeout),
      source_ip_(source_ip),
      source_port_(source_port),
      queue_depth_(std::min(
          queue_depth == 0 ? kDefaultQueueDepth : queue_depth,
          kMaxQueueDepth)) {}

LuaUdpServerTransfer::~LuaUdpServerTransfer() { Close(); }

std::shared_ptr<LuaUdpServerSubscription>
LuaUdpServerTransfer::EnsureSubscription() {
  std::lock_guard<std::mutex> lock(subscription_mutex_);
  if (subscription_ != nullptr && !subscription_->IsClosed()) {
    return subscription_;
  }

  auto listener = UdpListenerRegistry::Instance().Acquire(port_);
  auto subscription = std::make_shared<LuaUdpServerSubscription>(
      source_ip_, source_port_, queue_depth_);
  const uint64_t route_id = listener->Register(subscription);
  subscription->Attach(listener, route_id);
  subscription_ = subscription;
  return subscription_;
}

int LuaUdpServerTransfer::Flush() { return Connect(); }

int LuaUdpServerTransfer::Connect() {
  auto subscription = EnsureSubscription();
  auto listener = subscription == nullptr ? nullptr : subscription->Listener();
  return listener == nullptr ? -1 : listener->EnsureStarted();
}

int LuaUdpServerTransfer::Close() {
  std::shared_ptr<LuaUdpServerSubscription> subscription;
  {
    std::lock_guard<std::mutex> lock(subscription_mutex_);
    subscription.swap(subscription_);
  }
  if (subscription != nullptr) {
    subscription->Close();
  }
  return 0;
}

int LuaUdpServerTransfer::Send(const char *buf, size_t len) {
  if (len == 0) {
    Close();
    return 0;
  }
  if (buf == nullptr) {
    return -1;
  }

  auto subscription = EnsureSubscription();
  auto listener =
      subscription == nullptr ? nullptr : subscription->Listener();
  if (subscription == nullptr || listener == nullptr) {
    return -1;
  }

  const uint8_t *raw = reinterpret_cast<const uint8_t *>(buf);
  struct sockaddr_in remote_addr;
  memset(&remote_addr, 0, sizeof(remote_addr));
  remote_addr.sin_family = AF_INET;
  struct sockaddr_in last_remote_addr;
  const bool has_last_remote =
      subscription->LastRemoteAddress(&last_remote_addr);

  size_t payload_offset = 0;
  bool has_destination = false;
  if (len >= 12 && strncmp(buf, "server", 6) == 0) {
    payload_offset = 12;
    remote_addr.sin_addr.s_addr =
        htonl((static_cast<uint32_t>(raw[6]) << 24) |
              (static_cast<uint32_t>(raw[7]) << 16) |
              (static_cast<uint32_t>(raw[8]) << 8) |
              static_cast<uint32_t>(raw[9]));
    remote_addr.sin_port =
        htons(static_cast<uint16_t>((raw[10] << 8) | raw[11]));
    has_destination = ntohs(remote_addr.sin_port) != 0;
  } else if (len > kSourcePrefixSize) {
    struct sockaddr_in prefixed_addr;
    memset(&prefixed_addr, 0, sizeof(prefixed_addr));
    prefixed_addr.sin_family = AF_INET;
    prefixed_addr.sin_addr.s_addr =
        htonl((static_cast<uint32_t>(raw[0]) << 24) |
              (static_cast<uint32_t>(raw[1]) << 16) |
              (static_cast<uint32_t>(raw[2]) << 8) |
              static_cast<uint32_t>(raw[3]));
    prefixed_addr.sin_port =
        htons(static_cast<uint16_t>((raw[4] << 8) | raw[5]));

    char prefixed_ip[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &prefixed_addr.sin_addr, prefixed_ip,
              sizeof(prefixed_ip));
    const bool route_matches =
        has_last_remote
            ? prefixed_addr.sin_addr.s_addr ==
                      last_remote_addr.sin_addr.s_addr &&
                  prefixed_addr.sin_port == last_remote_addr.sin_port
            : source_ip_.empty() || source_ip_ == prefixed_ip;
    if (route_matches && ntohs(prefixed_addr.sin_port) != 0) {
      remote_addr = prefixed_addr;
      payload_offset = kSourcePrefixSize;
      has_destination = true;
    }
  }

  if (!has_destination) {
    remote_addr = last_remote_addr;
    has_destination = has_last_remote;
  }
  if (!has_destination && !source_ip_.empty() && source_port_ != 0) {
    remote_addr.sin_family = AF_INET;
    remote_addr.sin_port = htons(source_port_);
    has_destination =
        inet_pton(AF_INET, source_ip_.c_str(), &remote_addr.sin_addr) == 1;
  }
  if (!has_destination) {
    Error("LuaUdpServerTransfer send has no remote endpoint, route:{}:{} "
          "listen_port:{}",
          source_ip_.empty() ? "*" : source_ip_, source_port_, port_);
    return -1;
  }

  return listener->SendTo(raw + payload_offset, len - payload_offset,
                          remote_addr);
}

int LuaUdpServerTransfer::SendWithParam(
    const std::vector<uint8_t> &buf,
    const std::map<std::string, std::string> &param) {
  auto ip = param.find("ip");
  if (ip == param.end() || ip->second.empty()) {
    return -1;
  }

  uint16_t remote_port = 0;
  auto port = param.find("port");
  if (port == param.end() || !ParsePort(port->second, &remote_port)) {
    return -1;
  }

  struct sockaddr_in remote_addr;
  memset(&remote_addr, 0, sizeof(remote_addr));
  remote_addr.sin_family = AF_INET;
  remote_addr.sin_port = htons(remote_port);
  if (inet_pton(AF_INET, ip->second.c_str(), &remote_addr.sin_addr) != 1) {
    return -1;
  }

  auto subscription = EnsureSubscription();
  auto listener = subscription == nullptr ? nullptr : subscription->Listener();
  if (listener == nullptr) {
    return -1;
  }
  return listener->SendTo(buf.data(), buf.size(), remote_addr);
}

int LuaUdpServerTransfer::Recv(char *buf, size_t len) {
  return Recv(buf, len, timeout_);
}

int LuaUdpServerTransfer::CopyDatagramToBuffer(
    const LuaUdpServerDatagram &packet, char *buf, size_t buf_len,
    bool with_source) const {
  const size_t prefix = with_source ? kSourcePrefixSize : 0;
  if (buf == nullptr || buf_len < packet.payload.size() + prefix) {
    return -1;
  }

  if (with_source) {
    struct in_addr address;
    if (inet_pton(AF_INET, packet.source_ip.c_str(), &address) != 1) {
      return -1;
    }
    const uint32_t ip_host = ntohl(address.s_addr);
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

int LuaUdpServerTransfer::CopyDatagramToVector(
    const LuaUdpServerDatagram &packet, std::vector<uint8_t> &buf,
    bool with_source) const {
  const size_t prefix = with_source ? kSourcePrefixSize : 0;
  buf.assign(prefix + packet.payload.size(), 0);
  int ret = CopyDatagramToBuffer(packet, reinterpret_cast<char *>(buf.data()),
                                 buf.size(), with_source);
  if (ret < 0) {
    buf.clear();
  }
  return ret;
}

int LuaUdpServerTransfer::Recv(char *buf, size_t buf_len, int timeout_ms) {
  auto subscription = EnsureSubscription();
  auto listener = subscription == nullptr ? nullptr : subscription->Listener();
  if (subscription == nullptr || listener == nullptr ||
      listener->EnsureStarted() != 0) {
    return -1;
  }
  if (buf == nullptr) {
    return subscription->WaitForClose(timeout_ms);
  }

  LuaUdpServerDatagram packet;
  const int effective_timeout = timeout_ms < 0 ? timeout_ : timeout_ms;
  int ret = subscription->Pop(packet, nullptr, effective_timeout);
  if (ret <= 0) {
    return ret;
  }
  return CopyDatagramToBuffer(packet, buf, buf_len, false);
}

int LuaUdpServerTransfer::RecvWithParam(
    std::vector<uint8_t> &buf,
    const std::map<std::string, std::string> &param, int timeout_ms) {
  const bool with_source =
      (param.find("with_source") != param.end() &&
       (param.at("with_source") == "1" ||
        param.at("with_source") == "true"));

  auto subscription = EnsureSubscription();
  auto listener = subscription == nullptr ? nullptr : subscription->Listener();
  if (subscription == nullptr || listener == nullptr ||
      listener->EnsureStarted() != 0) {
    return -1;
  }

  LuaUdpServerDatagram packet;
  const int effective_timeout = timeout_ms <= 0 ? timeout_ : timeout_ms;
  int ret = subscription->Pop(packet, &param, effective_timeout);
  if (ret <= 0) {
    return ret;
  }
  return CopyDatagramToVector(packet, buf, with_source);
}

void LuaUdpServerTransfer::Reset(const std::string &param) {
  if (param == "cancel") {
    Close();
    return;
  }
  if (param == "active") {
    return;
  }

  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  uint16_t new_port = port_;
  if (auto it = maps.find("port"); it != maps.end()) {
    ParsePort(it->second, &new_port);
  }

  std::string new_source_ip = source_ip_;
  if (auto it = maps.find("source_ip"); it != maps.end()) {
    new_source_ip = it->second;
  }

  uint16_t new_source_port = source_port_;
  if (auto it = maps.find("source_port"); it != maps.end()) {
    if (it->second.empty()) {
      new_source_port = 0;
    } else {
      ParsePort(it->second, &new_source_port);
    }
  }

  size_t new_queue_depth = queue_depth_;
  if (auto it = maps.find("queue_depth"); it != maps.end()) {
    new_queue_depth = ParseQueueDepth(it->second, kDefaultQueueDepth);
  }

  if (new_port != port_ || new_source_ip != source_ip_ ||
      new_source_port != source_port_ ||
      new_queue_depth != queue_depth_) {
    Close();
    port_ = new_port;
    source_ip_ = new_source_ip;
    source_port_ = new_source_port;
    queue_depth_ = new_queue_depth;
  }
  if (auto it = maps.find("timeout");
      it != maps.end() && !it->second.empty()) {
    timeout_ = atoi(it->second.c_str());
  }
}

bool LuaUdpServerTransfer::IsConnected() {
  std::lock_guard<std::mutex> lock(subscription_mutex_);
  if (subscription_ == nullptr || subscription_->IsClosed()) {
    return false;
  }
  auto listener = subscription_->Listener();
  return listener != nullptr && listener->IsStarted();
}

END_TRANSFER_NAMESPACE
