

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "udp/udp_common_server_transfer.h"

#include "log/log.h"

#else
#include "pkg/iotransfer/udp/udp_common_server_transfer.h"

#endif
#include <iomanip>
#include <sstream>
BEGIN_TRANSFER_NAMESPACE
UdpCommonServerTransfer::UdpCommonServerTransfer(uint16_t port, int timeout) : port_(port), sockfd_(-1), running_(std::make_shared<std::atomic_bool>(false)), max_size_(1000) {
  Start();
}

UdpCommonServerTransfer::~UdpCommonServerTransfer() { Stop(); }

void UdpCommonServerTransfer::Start() {
  if (running_->load(std::memory_order_seq_cst)) {
    return;
  }

  sockfd_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (sockfd_ < 0) {
    std::cerr << "Failed to create socket" << std::endl;
    return;
  }

  struct sockaddr_in server_addr;
  std::memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
  server_addr.sin_port = htons(port_);

  if (bind(sockfd_, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    std::cerr << "Failed to bind socket" << std::endl;
    return;
  }

  // Set socket to non-blocking mode
  int flags = fcntl(sockfd_, F_GETFL, 0);
  if (flags == -1) {
    std::cerr << "Failed to get socket flags" << std::endl;
    return;
  }
  if (fcntl(sockfd_, F_SETFL, flags | O_NONBLOCK) == -1) {
    std::cerr << "Failed to set socket to non-blocking mode" << std::endl;
    return;
  }

  running_->store(true, std::memory_order_seq_cst);
  thread_ = std::make_unique<std::thread>(&UdpCommonServerTransfer::RecvThread, this);
}

void UdpCommonServerTransfer::Stop() {
  if (!running_->load(std::memory_order_seq_cst) || thread_ == nullptr) {
    return;
  }

  running_->store(false, std::memory_order_seq_cst);
  if (thread_->joinable()) {
    thread_->join();
  }

  if (sockfd_ >= 0) {
    close(sockfd_);
    sockfd_ = -1;
  }
}

void UdpCommonServerTransfer::RecvThread() {
  while (running_) {
    fd_set read_set;
    FD_ZERO(&read_set);
    FD_SET(sockfd_, &read_set);
    struct timeval timeout;
    timeout.tv_sec = 1;
    timeout.tv_usec = 0;

    int ret = select(sockfd_ + 1, &read_set, nullptr, nullptr, &timeout);
    Debug("recv code :{}", ret);
    if (ret == -1) {
      std::cerr << "Failed to select socket" << std::endl;
      continue;
    }
    if (ret == 0) {
      // Timeout
      continue;
    }

    if (FD_ISSET(sockfd_, &read_set)) {
      char buffer[1024];
      struct sockaddr_in client_addr;
      socklen_t client_addr_len = sizeof(client_addr);

      int n = recvfrom(sockfd_, buffer, sizeof(buffer), 0, (struct sockaddr *)&client_addr, &client_addr_len);
      Debug("recv code :{}", n);
      if (n <= 0) {
        std::cerr << "Failed to receive data" << std::endl;

        continue;
      }

      std::string data(buffer, n);

      std::unique_lock<std::mutex> lock(mutex_);

      Debug("recv data :{}", data);
      if (queue_.size() < max_size_) {
        queue_.push(data);
      }

      lock.unlock();
    }
  }
}

int UdpCommonServerTransfer::Flush() {
  if (!IsConnected()) {
    Connect();
  }
  return 0;
}

int UdpCommonServerTransfer::Connect() {
  if (sockfd_ == -1) {
    Start();
  }

  return 0;
}

int UdpCommonServerTransfer::Close() {
  Stop();
  return 0;
}

int UdpCommonServerTransfer::Send(const char *buf, size_t len) { return 0; }
void UdpCommonServerTransfer::UdpCommonServerTransfer::Reset(const std::string &param) { return; }
bool UdpCommonServerTransfer::IsConnected() { return sockfd_ != -1; }
int UdpCommonServerTransfer::Recv(char *buf, size_t len) {
  std::lock_guard<std::mutex> lock(mutex_);

  if (queue_.size() > 0) {
    std::string message = queue_.front();
    queue_.pop();
    std::memcpy(buf, message.c_str(), message.size());
    return message.size();
  }

  return 0;
}
int UdpCommonServerTransfer::Recv(char *buf, size_t buf_len, int tmo_ms) {
  std::lock_guard<std::mutex> lock(mutex_);

  if (queue_.size() > 0) {
    std::string message = queue_.front();
    queue_.pop();
    std::memcpy(buf, message.c_str(), message.size());
    return message.size();
  }

  return 0;
}
END_TRANSFER_NAMESPACE