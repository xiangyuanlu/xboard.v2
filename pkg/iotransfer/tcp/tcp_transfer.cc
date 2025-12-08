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
  snprintf(addr_, MAX_NAME, "%s", addr);
  port_ = port;
  timeout_ = timeout;
  socketfd_ = -1;
  
  // 创建 eventfd 用于中断 poll (非阻塞 + 执行时关闭)
  eventfd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (eventfd_ == -1) {
    Error("Failed to create eventfd: {}", strerror(errno));
  }
}

TcpTransfer::~TcpTransfer() {
  if (socketfd_ != -1) {
    close(socketfd_);
    socketfd_ = -1;
  }
  if (eventfd_ != -1) {
    close(eventfd_);
    eventfd_ = -1;
  }
}

int TcpTransfer::Connect() {
  int rc = ConnectNonb();
  if (rc != 0) {
    return -1;
  }
  return 0;
}

bool TcpTransfer::IsConnected() { return socketfd_ != -1; }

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
    Error("getaddrinfo error: {}", gai_strerror(rc));
    return -1;
  }
  for (rp = ainfo; rp != NULL; rp = rp->ai_next) {
    rp = ainfo;

    socketfd_ = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
    if (socketfd_ == -1) {
      rc = -1;
      Error("create socket error: {}", strerror(errno));
      continue;
    }
    rc = SetSockOptions();
    if (rc == -1) {
      close(socketfd_);
      socketfd_ = -1;
      Error("SetSockOptions error");
      continue;
    }
    if (rp->ai_family == AF_INET) {
      ((struct sockaddr_in*)rp->ai_addr)->sin_port = htons(port_);
    } else if (rp->ai_family == AF_INET6) {
      ((struct sockaddr_in6*)rp->ai_addr)->sin6_port = htons(port_);
    } else {
      close(socketfd_);
      socketfd_ = -1;
      Error("undefined family tyep {}", rp->ai_family);
      return -1;
    }

    rc = connect(socketfd_, rp->ai_addr, rp->ai_addrlen);
    if (rc == -1 && errno == EINPROGRESS) {
      struct pollfd pfd;
      pfd.fd = socketfd_;
      pfd.events = POLLOUT | POLLERR | POLLHUP | POLLNVAL;
      rc = poll(&pfd, 1, 100);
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
int TcpTransfer::SetSockOptions() {
  int rc = -1;
  int option;
  //  set tcp no delay flag
  option = -1;
  rc = setsockopt(socketfd_, IPPROTO_TCP, TCP_NODELAY, (const void*)&option, sizeof(int));
  if (rc == -1) {
    return rc;
  }
  //  set tcp no block
  unsigned long opt = 1;
  if (ioctl(socketfd_, FIONBIO, &opt)) {
    return -1;
  }
  return 0;
}

int TcpTransfer::Close() {
  if (socketfd_ != -1) {
    close(socketfd_);
  }
  socketfd_ = -1;
  return 0;
}

bool TcpTransfer::isConnectd() {
  if (socketfd_ == -1) {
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
      Info("TcpTransfer write event fd");
      ssize_t ret = write(eventfd_, &value, sizeof(value));
      if (ret != sizeof(value)) {
        Error("Failed to write eventfd: {}", strerror(errno));
      }
    }
    return 0;  // 返回 0 表示中断通知已发送
  }

  if (!isConnectd()) {
    std::string add(addr_);
    Error("TcpTransfer not connect in send, ip:{} port:{} timeout:{} t_cancel_:{}", add, port_, timeout_, t_cancel_);
    int tm_step = 20;
    int tm_escap = 0;
    while(tm_escap < timeout_){
      tm_escap += tm_step;
      std::this_thread::sleep_for(std::chrono::milliseconds(tm_step));
      if(true == t_cancel_){
        break;
      }
    }
    return -1;
  }

  size_t transferred = 0;
  int n = 0;
  // 循环发送所有数据
  for (transferred = 0; transferred < len; transferred += n) {
    n = send(socketfd_, buf + transferred, len - transferred, MSG_NOSIGNAL);
    if (0 == n || -1 == n) {  // 出错或收到EOF
      if ((n == -1) && (errno == EWOULDBLOCK || errno == ENOBUFS)) {
        int rtn = HandleWriteReady(socketfd_, timeout_);
        if (rtn != -1) {
          n = 0;
          continue;
        }
      }
      Close();
      std::string add(addr_);
      Error("TcpTransfer send faild skt will close, ip:{} port:{} timeout:{}", add, port_, timeout_);
      std::this_thread::sleep_for(std::chrono::milliseconds(timeout_));
      return -1;  // TODO(jzhli) add error code
    }
  }
  return transferred;
}

int TcpTransfer::Flush() {
  char buf[128];
  if (!isConnectd()) {
    return -1;
  }
  int n = read(socketfd_, buf, sizeof(buf));
  while (n > 0) {
    n = read(socketfd_, buf, sizeof(buf));
  }
  if (n == 0) {
    Error("TcpTransfer flush read n == 0 close");
    Close();
    return -1;
  }
  return 0;
}

int TcpTransfer::Recv(char* buf, size_t len) {
  if (!isConnectd()) {
    return -1;
  }
  size_t transferred = 0;
  int n = 0;
  // 循环收取所有数据
  int retryNum = 100;
  for (transferred = 0; transferred < len; transferred += n) {
    n = recv(socketfd_, buf + transferred, len - transferred, 0);
    Error("TcpTransfer recv n:{} errno:{}", n, errno);
    if (0 == n) {  // 收到EOF
      Error("TcpTransfer recv before close");
      Close();
      return -1;
    }
    if (-1 == n) {  // 出错
      if ((errno == EWOULDBLOCK) && (retryNum > 0)) {
        int rtn = HandleReadReady(socketfd_, timeout_);
        if (rtn != -1) {
          n = 0;
          --retryNum;
          continue;
        }
      }
      if (retryNum <= 0) {
        Error("TcpTransfer recv retryTimes limiout, errno {}", strerror(errno));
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
    if (timeout_ > tmo_ms && eventfd_ != -1) {
      pfds[0].fd = eventfd_;
      pfds[0].events = POLLIN;
      pfds[0].revents = 0;
      nfds = 1;
      rc = poll(pfds, nfds, timeout_- tmo_ms);
      Error("TcpTransfer recv should eclapse all timeout:{} already_to:{} rc:{}", timeout_, tmo_ms, rc);
    }
    return rc;
  }

  if (!isConnectd()) {
    return -1;
  }
  int n = 0;
  n = recv(socketfd_, buf, buf_len, 0);
  // socket出错，比如连接已断开
  if (0 == n) {  // 收到EOF
    Error("TcpTransfer recv n==0 before close");
    close(socketfd_);
    socketfd_ = -1;
    return -1;
  }
  //当前无数据可接收
  if (-1 == n) {
    //无数据可接收，errno为重试，就对接收动作启用超时。
    if (n == -1 && (errno == EWOULDBLOCK)) {
      int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
      int rtn = HandleReadReady(socketfd_, tmo_effect);
      //超时
      if (-1 == rtn && EINTR == errno) {
        // timeout do not close
        // Close();
        return -2;
      }
      if (-1 == rtn && ETIME == errno) {
        // timeout do not close
        // Close();
        return -3;
      }
      //有数据需要读
      if (rtn != -1) {
        n = recv(socketfd_, buf, buf_len, 0);
        return n;
      }
    }
    // timeout do not close
    // Close();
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
      Info("TcpTransfer recv exit signl from eventfd");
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
  snprintf(addr_, MAX_NAME, "%s", maps["ip"].c_str());
  port_ = atoi(maps["port"].c_str());
  timeout_ = atoi(maps["timeout"].c_str());

  Close();
  Connect();
}
END_TRANSFER_NAMESPACE
