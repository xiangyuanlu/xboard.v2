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
#include <sys/eventfd.h>
#include <unistd.h>

// TCP_USER_TIMEOUT: Linux 2.6.37+ / glibc 2.18+。对老 header 兜底，避免编译失败。
#ifndef TCP_USER_TIMEOUT
#define TCP_USER_TIMEOUT 18
#endif

#include <cerrno>
#include <cstring>
#include <thread>
#include <chrono>

#include "log/log.h"
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "macro.h"
#include "strings/x_split.h"
#include "tcp/tcp_transfer.h"
#else
#include "pkg/iotransfer/macro.h"
#include "pkg/iotransfer/tcp/tcp_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE
TcpTransfer::TcpTransfer(const char* addr, uint16_t port, int timeout) {
  memset(addr_, 0, MAX_NAME);
  memset(master_addr_, 0, MAX_NAME);
  memset(slave_addr_, 0, MAX_NAME);
  
  snprintf(addr_, MAX_NAME, "%s", addr);
  port_ = port;
  timeout_ = timeout;
  socketfd_ = -1;
  socketfd_master_ = -1;
  socketfd_slave_ = -1;
  dual_mode_ = false;
  use_master_ = true;
  
  // 检查是否是双IP模式（格式：ip1,ip2）
  std::string addr_str(addr);
  size_t comma_pos = addr_str.find(',');
  if (comma_pos != std::string::npos && comma_pos > 0 && comma_pos < addr_str.length() - 1) {
    // 双IP模式
    dual_mode_ = true;
    std::string ip1 = addr_str.substr(0, comma_pos);
    std::string ip2 = addr_str.substr(comma_pos + 1);
    
    // 去除空格
    ip1.erase(0, ip1.find_first_not_of(" \t"));
    ip1.erase(ip1.find_last_not_of(" \t") + 1);
    ip2.erase(0, ip2.find_first_not_of(" \t"));
    ip2.erase(ip2.find_last_not_of(" \t") + 1);
    
    snprintf(master_addr_, MAX_NAME, "%s", ip1.c_str());
    snprintf(slave_addr_, MAX_NAME, "%s", ip2.c_str());
    
    Info("TcpTransfer dual mode enabled: master={}, slave={}", master_addr_, slave_addr_);
  }
  
  // 创建 eventfd 用于中断 poll (非阻塞 + 执行时关闭)
  eventfd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (eventfd_ == -1) {
    Error("Failed to create eventfd: {}", strerror(errno));
  }
}

TcpTransfer::~TcpTransfer() {
  if (dual_mode_) {
    if (socketfd_master_ != -1) {
      close(socketfd_master_);
      socketfd_master_ = -1;
    }
    if (socketfd_slave_ != -1) {
      close(socketfd_slave_);
      socketfd_slave_ = -1;
    }
  } else {
    if (socketfd_ != -1) {
      close(socketfd_);
      socketfd_ = -1;
    }
  }
  if (eventfd_ != -1) {
    close(eventfd_);
    eventfd_ = -1;
  }
}

int TcpTransfer::GetActiveSocket() const {
  if (dual_mode_) {
    return use_master_ ? socketfd_master_ : socketfd_slave_;
  }
  return socketfd_;
}

int TcpTransfer::Connect() {
  if (dual_mode_) {
    // 双socket模式：尝试连接当前选择的socket
    const char* target_addr = use_master_ ? master_addr_ : slave_addr_;
    int& target_sockfd = use_master_ ? socketfd_master_ : socketfd_slave_;
    
    Info("TcpTransfer dual mode: connecting to {} ({})", 
         use_master_ ? "master" : "slave", target_addr);
    
    int rc = ConnectToAddr(target_addr, target_sockfd);
    if (rc != 0) {
      Error("Failed to connect to {} ({})", use_master_ ? "master" : "slave", target_addr);
      return -1;
    }
    
    Info("Successfully connected to {} ({})", use_master_ ? "master" : "slave", target_addr);
    return 0;
  } else {
    // 单socket模式
    int rc = ConnectNonb();
    if (rc != 0) {
      return -1;
    }
    return 0;
  }
}

bool TcpTransfer::IsConnected() { 
  if (dual_mode_) {
    return GetActiveSocket() != -1;
  }
  return socketfd_ != -1; 
}

int TcpTransfer::ConnectToAddr(const char* addr, int& sockfd) {
  int rc = -1;

  struct addrinfo hints;
  struct addrinfo *ainfo, *rp;
  memset(&hints, 0, sizeof(struct addrinfo));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_IP;
  rc = getaddrinfo(addr, NULL, &hints, &ainfo);
  if (rc) {
    Error("getaddrinfo addr:{} error:{}", addr ? addr : "(null)", gai_strerror(rc));
    return -1;
  }
  for (rp = ainfo; rp != NULL; rp = rp->ai_next) {
    rp = ainfo;

    sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
    if (sockfd == -1) {
      rc = -1;
      Error("create socket error addr:{}:{} err:{}", addr ? addr : "(null)", port_, strerror(errno));
      continue;
    }
    rc = SetSockOptionsForFd(sockfd);
    if (rc == -1) {
      close(sockfd);
      sockfd = -1;
      Error("SetSockOptionsForFd error addr:{}:{}", addr ? addr : "(null)", port_);
      continue;
    }
    if (rp->ai_family == AF_INET) {
      ((struct sockaddr_in*)rp->ai_addr)->sin_port = htons(port_);
    } else if (rp->ai_family == AF_INET6) {
      ((struct sockaddr_in6*)rp->ai_addr)->sin6_port = htons(port_);
    } else {
      close(sockfd);
      sockfd = -1;
      Error("undefined family type {} addr:{}:{}", rp->ai_family, addr ? addr : "(null)", port_);
      freeaddrinfo(ainfo);
      return -1;
    }

    rc = connect(sockfd, rp->ai_addr, rp->ai_addrlen);
    if (rc == -1 && errno == EINPROGRESS) {
      struct pollfd pfd;
      pfd.fd = sockfd;
      pfd.events = POLLOUT | POLLERR | POLLHUP | POLLNVAL;
      // 1000ms：保证 SYN-ACK 即使在系统繁忙时也能被协议栈处理完，
      // 避免应用层在 100ms 抢先 close() 把已经收到 SYN-ACK 的 socket 拆掉，
      // 导致后续握手永远完不成。TCP_USER_TIMEOUT 仍然兜底，poll 不会无限阻塞。
      rc = poll(&pfd, 1, timeout_);
      if (rc <= 0 || pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        close(sockfd);
        sockfd = -1;
        continue;
      }
      int optval;
      socklen_t optlen = sizeof(optval);
      rc = getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &optval, &optlen);
      if (rc == 0 && optval == 0) {
        freeaddrinfo(ainfo);
        return 0;
      } else {
        close(sockfd);
        sockfd = -1;
        continue;
      }
    } else if (rc == 0) {
      freeaddrinfo(ainfo);
      return 0;
    }
  }

  freeaddrinfo(ainfo);
  return rc;
}

int TcpTransfer::ConnectNonb() {
  int rc = -1;

  struct addrinfo hints;
  struct addrinfo *ainfo, *rp;
  memset(&hints, 0, sizeof(struct addrinfo));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_IP;
  rc = getaddrinfo(addr_, NULL, &hints, &ainfo);
  if (rc) {
    Error("getaddrinfo addr:{} error:{}", addr_ ? addr_ : "(null)", gai_strerror(rc));
    return -1;
  }
  for (rp = ainfo; rp != NULL; rp = rp->ai_next) {
    rp = ainfo;

    socketfd_ = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
    if (socketfd_ == -1) {
      rc = -1;
      Error("create socket error addr:{}:{} err:{}", addr_ ? addr_ : "(null)", port_, strerror(errno));
      continue;
    }
    rc = SetSockOptions();
    if (rc == -1) {
      close(socketfd_);
      socketfd_ = -1;
      Error("SetSockOptions error addr:{}:{}", addr_ ? addr_ : "(null)", port_);
      continue;
    }
    if (rp->ai_family == AF_INET) {
      ((struct sockaddr_in*)rp->ai_addr)->sin_port = htons(port_);
    } else if (rp->ai_family == AF_INET6) {
      ((struct sockaddr_in6*)rp->ai_addr)->sin6_port = htons(port_);
    } else {
      close(socketfd_);
      socketfd_ = -1;
      Error("undefined family tyep {} addr:{}:{}", rp->ai_family, addr_ ? addr_ : "(null)", port_);
      return -1;
    }

    rc = connect(socketfd_, rp->ai_addr, rp->ai_addrlen);
    if (rc == -1 && errno == EINPROGRESS) {
      struct pollfd pfd;
      pfd.fd = socketfd_;
      pfd.events = POLLOUT | POLLERR | POLLHUP | POLLNVAL;
      // 1000ms：保证 SYN-ACK 即使在系统繁忙时也能被协议栈处理完，
      // 避免应用层在 100ms 抢先 close() 把已经收到 SYN-ACK 的 socket 拆掉，
      // 导致后续握手永远完不成。TCP_USER_TIMEOUT 仍然兜底，poll 不会无限阻塞。
      rc = poll(&pfd, 1, timeout_);
      if (rc <= 0 || pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        close(socketfd_);
        socketfd_ = -1;
        // Error("poll failed, errno:{}", errno);
        continue;  // TODO(error numb) timeout or failed
      }
      int optval;
      socklen_t optlen = sizeof(optval);
      rc = getsockopt(socketfd_, SOL_SOCKET, SO_ERROR, &optval, &optlen);
      if (rc == 0 && optval == 0) {
        return 0;
      } else {
        close(socketfd_);
        socketfd_ = -1;
        continue;
      }
    }
  }

  freeaddrinfo(ainfo);

  return rc;
}
int TcpTransfer::SetSockOptionsForFd(int sockfd) {
  int rc = -1;
  int option;
  
  // 设置 TCP no delay 标志
  option = 1;
  rc = setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, (const void*)&option, sizeof(int));
  if (rc == -1) {
    Error("Failed to set TCP_NODELAY: {}", strerror(errno));
    return rc;
  }
  
  // 启用 TCP keep-alive
  option = 1;
  rc = setsockopt(sockfd, SOL_SOCKET, SO_KEEPALIVE, (const void*)&option, sizeof(int));
  if (rc == -1) {
    Error("Failed to set SO_KEEPALIVE: {}", strerror(errno));
    return rc;
  }
  
  // 设置 keep-alive 空闲时间为 1 秒
  option = 30;
  rc = setsockopt(sockfd, IPPROTO_TCP, TCP_KEEPIDLE, (const void*)&option, sizeof(int));
  if (rc == -1) {
    Error("Failed to set TCP_KEEPIDLE: {}", strerror(errno));
    return rc;
  }
  
  // 设置 keep-alive 探测包发送间隔为 1 秒
  option = 5;
  rc = setsockopt(sockfd, IPPROTO_TCP, TCP_KEEPINTVL, (const void*)&option, sizeof(int));
  if (rc == -1) {
    Error("Failed to set TCP_KEEPINTVL: {}", strerror(errno));
    return rc;
  }
  
  // 设置 keep-alive 探测次数为 3 次
  option = 3;
  rc = setsockopt(sockfd, IPPROTO_TCP, TCP_KEEPCNT, (const void*)&option, sizeof(int));
  if (rc == -1) {
    Error("Failed to set TCP_KEEPCNT: {}", strerror(errno));
    return rc;
  }

  // TCP_USER_TIMEOUT: 当 socket 有未 ACK 数据时，对端在该时长内不回 ACK，
  // 内核会直接把 socket 标记为 ETIMEDOUT，不必等到 tcp_retries2 (默认 ~15 分钟) 才放弃。
  // SO_KEEPALIVE 仅在连接空闲 TCP_KEEPIDLE 后才会触发探测，500ms 高频轮询场景下
  // 永远进不到空闲窗口，无法感知 dead peer。这里取应用层 timeout_ 作为兜底。
  option = (timeout_ > 0) ? timeout_ : 5000;
  if (setsockopt(sockfd, IPPROTO_TCP, TCP_USER_TIMEOUT, (const void*)&option, sizeof(int)) == -1) {
    Error("Failed to set TCP_USER_TIMEOUT (kernel <2.6.37 or unsupported?): {}", strerror(errno));
  }

  // 设置 TCP 非阻塞模式
  unsigned long opt = 1;
  if (ioctl(sockfd, FIONBIO, &opt)) {
    Error("Failed to set non-blocking mode: {}", strerror(errno));
    return -1;
  }
  
  return 0;
}

int TcpTransfer::SetSockOptions() {
  return SetSockOptionsForFd(socketfd_);
}

int TcpTransfer::Close() {
  if (dual_mode_) {
    // 双socket模式：关闭当前socket并切换到另一个
    int& current_sockfd = use_master_ ? socketfd_master_ : socketfd_slave_;
    if (current_sockfd != -1) {
      close(current_sockfd);
      current_sockfd = -1;
    }
    
    // 切换到另一个socket
    use_master_ = !use_master_;
    Info("TcpTransfer switched to {} mode", use_master_ ? "master" : "slave");
  } else {
    // 单socket模式
    if (socketfd_ != -1) {
      close(socketfd_);
    }
    socketfd_ = -1;
  }
  return 0;
}

bool TcpTransfer::isConnectd() {
  int active_sock = GetActiveSocket();
  if (active_sock == -1) {
    if (Connect() == 0) {
      return true;
    }
    return false;
  }
  return true;
}

int TcpTransfer::Send(const char* buf, size_t len) {
  // len=0 作为中断事件通知
  if (0 == len) {
    // 写入 eventfd 来立即中断正在进行的 poll
    if (eventfd_ != -1) {
      uint64_t value = 1;
      Info("TcpTransfer write event fd  addr:{} port:{} eventfd:{}", addr_, port_, eventfd_);
      ssize_t ret = write(eventfd_, &value, sizeof(value));
      if (ret != sizeof(value)) {
        Error("Failed to write eventfd: {}", strerror(errno));
      }
    }
    return 0;  // 返回 0 表示中断通知已发送
  }

  if (!isConnectd()) {
    if (lastSendOk_) {
      Error("TcpTransfer not connect in send, ip:{} port:{} timeout:{} t_cancel_:{}", addr_, port_, timeout_, t_cancel_);
      lastSendOk_ = false;
    }
    // 不再在这里 sleep timeout_ 毫秒：
    // - isConnectd() 内部的 Connect() 已经走过一次 1000ms 的握手 poll，节奏控制由内核兜底；
    // - 上层 PingpongCommandExecutor 自己有重试/退避逻辑，再叠 5s 会把掉线恢复时长放大数倍。
    int tm_step = 20;
    int tm_escap = 0;
    while(tm_escap < timeout_){
      tm_escap += tm_step;
      std::this_thread::sleep_for(std::chrono::milliseconds(tm_step));
      if(true == t_cancel_){
        break;
      }
    }
    return kTransferSendClosed;  //socket 已关闭(本次或之前)，上层应清空连接级累计
  }

  size_t transferred = 0;
  int n = 0;
  int active_sock = GetActiveSocket();
  // 循环发送所有数据
  for (transferred = 0; transferred < len; transferred += n) {
    n = send(active_sock, buf + transferred, len - transferred, MSG_NOSIGNAL);
    if (0 == n || -1 == n) {  // 出错或收到EOF
      if ((n == -1) && (errno == EWOULDBLOCK || errno == ENOBUFS)) {
        int rtn = HandleWriteReady(active_sock, timeout_);
        if (rtn != -1) {
          n = 0;
          continue;
        }
      }
      Close();
      if (lastSendOk_) {
        Error("TcpTransfer send failed, closing socket, ip:{} port:{} timeout:{}", addr_, port_, timeout_);
        lastSendOk_ = false;
      }
      // 不再 sleep timeout_ 毫秒：close 的目的是让下次 Send 触发重连；继续阻塞 5s 会让
      // "send 失败 → 第一个 SYN" 之间出现完全空白窗口（pcap 实测 ~5s），把掉线恢复时长放大数倍。
      // 重试节奏交给上层 PingpongCommandExecutor::Exec 控制。
      return kTransferSendClosed;  //socket 在本次 Send 中被 Close，上层应清空连接级累计
    }
  }
  lastSendOk_ = true;
  return transferred;
}

int TcpTransfer::Flush() {
  char buf[128];
  // Flush 仅用于清空已建立连接上的脏数据，不应承担"建连"职责。
  // 若直接调用 isConnectd() 会触发一次 Connect()，导致 command_executor::Do() 的
  // Flush+Send 路径在断线后每轮各发一次 SYN（pcap 实测每轮 2 个 SYN，前一个握手在 100ms
  // 后被 close 抢掉，永远连不上）。这里改成只看当前 socket 状态，建连交给 Send 统一处理。
  if (GetActiveSocket() == -1) {
    return 0;
  }
  int active_sock = GetActiveSocket();
  int n = read(active_sock, buf, sizeof(buf));
  while (n > 0) {
    n = read(active_sock, buf, sizeof(buf));
  }
  if (n == 0) {
    Error("TcpTransfer flush read n == 0 close, ip:{} port:{}", addr_ ? addr_ : "(null)", port_);
    Close();
    //socket 在 Flush 中被 Close，与 Send 行为一致地通知上层清空连接级累计计数
    return kTransferSendClosed;
  }
  return 0;
}

int TcpTransfer::Recv(char* buf, size_t len) {
  if (!isConnectd()) {
    return -1;
  }
  size_t transferred = 0;
  int n = 0;
  int active_sock = GetActiveSocket();
  // 循环收取所有数据
  int retryNum = 100;
  for (transferred = 0; transferred < len; transferred += n) {
    n = recv(active_sock, buf + transferred, len - transferred, 0);
    Debug("TcpTransfer recv n:{} errno:{}", n, errno);
    if (0 == n) {  // 收到EOF
      Error("TcpTransfer recv before close, ip:{} port:{}", addr_ ? addr_ : "(null)", port_);
      Close();
      return -1;
    }
    if (-1 == n) {  // 出错
      if ((errno == EWOULDBLOCK) && (retryNum > 0)) {
        int rtn = HandleReadReady(active_sock, timeout_);
        if (rtn != -1) {
          n = 0;
          --retryNum;
          continue;
        }
      }
      if (retryNum <= 0) {
        Error("TcpTransfer recv retryTimes limiout, ip:{} port:{} errno:{}", addr_ ? addr_ : "(null)", port_, strerror(errno));
      }
      // Close();
      return -1;  // TODO(jzhli) add error code
    }
  }
  return transferred;
}

int TcpTransfer::Recv(char* buf, size_t buf_len, int tmo_ms) {
  if(nullptr == buf){
    struct pollfd pfds[1];
    int nfds = 1;
    int rc = 0;

    // 监听 eventfd (用于中断)
    if (eventfd_ != -1) {
      int wait_ms = timeout_;
      if (tmo_ms > 0) {
        if (tmo_ms >= timeout_) {
          return 0;
        }
        wait_ms = timeout_ - tmo_ms;
      }
      pfds[0].fd = eventfd_;
      pfds[0].events = POLLIN;
      pfds[0].revents = 0;
      nfds = 1;
      rc = poll(pfds, nfds, wait_ms);
      // Error("TcpTransfer recv should eclapse all timeout:{} already_to:{} rc:{}", timeout_, tmo_ms, rc);
    }
    return rc;
  }

  if (!isConnectd()) {
    return -1;
  }
  int active_sock = GetActiveSocket();
  int n = 0;
  n = recv(active_sock, buf, buf_len, 0);
  // socket出错，比如连接已断开
  if (0 == n) {  // 收到EOF
    Error("TcpTransfer recv n==0 before close, ip:{} port:{}", addr_ ? addr_ : "(null)", port_);
    if (dual_mode_) {
      int& current_sockfd = use_master_ ? socketfd_master_ : socketfd_slave_;
      close(current_sockfd);
      current_sockfd = -1;
    } else {
      close(socketfd_);
      socketfd_ = -1;
    }
    return -1;
  }
  //当前无数据可接收
  if (-1 == n) {
    //无数据可接收，errno为重试，就对接收动作启用超时。
    if (errno == EWOULDBLOCK || errno == EAGAIN) {
      int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
      int rtn = HandleReadReady(active_sock, tmo_effect);
      //应用层主动取消（eventfd 触发）
      if (-1 == rtn && EINTR == errno) {
        // timeout do not close
        // Close();
        return -2;
      }
      //应用层 poll 超时——内核可能仍在重传，连接保留供下次重试
      if (-1 == rtn && ETIME == errno) {
        // timeout do not close
        // Close();
        return -3;
      }
      //有数据需要读
      if (rtn != -1) {
        n = recv(active_sock, buf, buf_len, 0);
        return n;
      }
      //fall through: poll 拿到 socket 错误事件 (POLLERR/POLLHUP/POLLNVAL)，按硬错误处理
    }
    //真错误（ETIMEDOUT/ECONNRESET/EPIPE/EHOSTUNREACH 等）：内核已判定 socket 死亡，
    //必须主动 Close 并让上层下次走重连，否则 isConnectd() 仍返回 true，
    //应用层会持续向死 socket 灌请求，旧请求堆积在内核 send 队列里，
    //对端恢复时会被一次性"轰炸"造成回包错乱。
    int saved_errno = errno;
    if (saved_errno != EWOULDBLOCK && saved_errno != EAGAIN && saved_errno != EINTR) {
      Error("TcpTransfer recv hard error, closing sockfd. ip:{} port:{} errno={} {}",
            addr_, port_, saved_errno, strerror(saved_errno));
      Close();
    }
    return -1;
  }
  return n;
}

int TcpTransfer::HandleReady(int fd, int timeout, int read_ready, int write_ready, int exception_ready) {
  // 使用 pollfd 数组同时监听 socket fd 和 eventfd
  struct pollfd pfds[2];
  int nfds = 1;
  
  // 监听 socket fd
  pfds[0].fd = fd;
  pfds[0].events = read_ready ? POLLIN : 0;
  if (write_ready) {
    pfds[0].events |= POLLOUT;
  }
  if (exception_ready) {
    pfds[0].events |= POLLERR | POLLHUP | POLLNVAL;
  }
  pfds[0].revents = 0;
  
  // 监听 eventfd (用于中断)
  if (eventfd_ != -1) {
    pfds[1].fd = eventfd_;
    pfds[1].events = POLLIN;
    pfds[1].revents = 0;
    nfds = 2;
  }

  int rc = poll(pfds, nfds, timeout);

  if (rc == 0) {
    // 超时
    errno = ETIME;
    return -1;
  } else if (rc > 0) {
    // 检查是否是 eventfd 被触发（中断信号）
    if (nfds == 2 && (pfds[1].revents & POLLIN)) {
      // 读取并清除 eventfd
      Info("TcpTransfer addr:{} port:{} recv exit signl from eventfd", addr_, port_);
      uint64_t value;
      read(eventfd_, &value, sizeof(value));
      errno = EINTR;
      return -1;
    }
    
    // socket fd 有事件
    if (pfds[0].revents & (POLLIN | POLLOUT)) {
      return rc;
    }
    
    // 错误事件
    if (pfds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
      int socket_error = 0;
      socklen_t optlen = sizeof(socket_error);
      if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &socket_error, &optlen) == 0 &&
          socket_error != 0) {
        errno = socket_error;
      } else if (pfds[0].revents & POLLNVAL) {
        errno = EBADF;
      } else if (pfds[0].revents & POLLHUP) {
        errno = ECONNRESET;
      } else {
        errno = EIO;
      }
      return -1;
    }
  }
  
  // poll 出错
  return -1;
}

int TcpTransfer::HandleReadReady(int fd, int timeout) { return HandleReady(fd, timeout, 1, 0, 0); }

int TcpTransfer::HandleWriteReady(int fd, int timeout) { return HandleReady(fd, timeout, 0, 1, 0); }

void TcpTransfer::Destroy() { return; }

void TcpTransfer::Reset(const std::string& param) {
  if("cancel" == param){
    Info("set t_cancel true");
    t_cancel_ = true;
    return;
  }
  if("active" == param){
    Info("set t_cancel false");
    t_cancel_ = false;
    return;
  }
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);

  memset(addr_, 0, MAX_NAME);
  memset(master_addr_, 0, MAX_NAME);
  memset(slave_addr_, 0, MAX_NAME);
  
  std::string new_addr = maps["ip"];
  snprintf(addr_, MAX_NAME, "%s", new_addr.c_str());
  port_ = atoi(maps["port"].c_str());
  timeout_ = atoi(maps["timeout"].c_str());
  
  // 重新检查是否是双IP模式
  size_t comma_pos = new_addr.find(',');
  if (comma_pos != std::string::npos && comma_pos > 0 && comma_pos < new_addr.length() - 1) {
    dual_mode_ = true;
    std::string ip1 = new_addr.substr(0, comma_pos);
    std::string ip2 = new_addr.substr(comma_pos + 1);
    
    // 去除空格
    ip1.erase(0, ip1.find_first_not_of(" \t"));
    ip1.erase(ip1.find_last_not_of(" \t") + 1);
    ip2.erase(0, ip2.find_first_not_of(" \t"));
    ip2.erase(ip2.find_last_not_of(" \t") + 1);
    
    snprintf(master_addr_, MAX_NAME, "%s", ip1.c_str());
    snprintf(slave_addr_, MAX_NAME, "%s", ip2.c_str());
    
    Info("TcpTransfer Reset: dual mode enabled: master={}, slave={}", master_addr_, slave_addr_);
  } else {
    dual_mode_ = false;
  }

  Close();
  Connect();
}
END_TRANSFER_NAMESPACE
