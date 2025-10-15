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
#include "pkg/net/traceroute.h"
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
}

TcpTransfer::~TcpTransfer() {
  close(socketfd_);
  socketfd_ = -1;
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
        Error("poll failed, errno:{}", errno);
        tracerouteByOrder(addr_);  // 跟踪路由节点
        continue;  // TODO(error numb) timeout or failed
      }
      int optval;
      socklen_t optlen = sizeof(optval);
      rc = getsockopt(socketfd_, SOL_SOCKET, SO_ERROR, &optval, &optlen);
      if (rc == 0 && optval == 0) {
        int keepalive = 1;
        if (setsockopt(socketfd_, SOL_SOCKET, SO_KEEPALIVE, &keepalive,
                       sizeof(keepalive))) {
          Error("Warning: Failed to set SO_KEEPALIVE: {}", strerror(errno));
        } else {
          // 设置更积极的keepalive参数
          int keepidle = 30;   // 30秒空闲后开始探测
          int keepintvl = 10;  // 10秒探测一次
          int keepcnt = 3;     // 尝试3次
          setsockopt(socketfd_, IPPROTO_TCP, TCP_KEEPIDLE, &keepidle,
                     sizeof(keepidle));
          setsockopt(socketfd_, IPPROTO_TCP, TCP_KEEPINTVL, &keepintvl,
                     sizeof(keepintvl));
          setsockopt(socketfd_, IPPROTO_TCP, TCP_KEEPCNT, &keepcnt,
                     sizeof(keepcnt));
        }
        // 首次连接成功，跟踪路由节点作为基准
        Info("TCP connection established to {}", addr_);
        tracerouteByOrder(addr_);
        return 0;
      } else {
        close(socketfd_);
        socketfd_ = -1;
        Error("getsockopt failed, optval:{}", optval);
        tracerouteByOrder(addr_);  // 跟踪路由节点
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
  rc = setsockopt(socketfd_, IPPROTO_TCP, TCP_NODELAY, (const void*)&option,
                  sizeof(int));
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
  if (!isConnectd()) {
    return -1;
  }
  size_t transferred = 0;
  int n = 0;
  // 循环发送所有数据
  for (transferred = 0; transferred < len; transferred += n) {
    n = send(socketfd_, buf + transferred, len - transferred, MSG_NOSIGNAL);
    if (0 == n || -1 == n) {  // 出错或收到EOF
      if ((n == -1) &&
          (errno == EWOULDBLOCK || errno == ENOBUFS || errno == EINTR)) {
        int rtn = HandleWriteReady(socketfd_, timeout_);
        if (rtn != -1) {
          n = 0;
          continue;
        }
      }
      Close();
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
  for (transferred = 0; transferred < len; transferred += n) {
    n = recv(socketfd_, buf + transferred, len - transferred, MSG_NOSIGNAL);
    if (0 == n) {  // 收到EOF
      Error("Recv failed, received EOF from {}", addr_);
      tracerouteByOrder(addr_);  // 跟踪路由节点
      Close();
      return -1;
    }
    if (-1 == n) {  // 出错
      if (errno == EWOULDBLOCK || errno == EINTR) {
        int rtn = HandleReadReady(socketfd_, timeout_);
        if (rtn != -1) {
          n = 0;
          continue;
        }
      }
      Error("Recv failed, errno:{} from {}", errno, addr_);
      tracerouteByOrder(addr_);  // 跟踪路由节点
      return -1;  // TODO(jzhli) add error code
    }
  }
  return transferred;
}

int TcpTransfer::Recv(char* buf, size_t buf_len, int tmo_ms) {
  if (!isConnectd()) {
    return -1;
  }
  int n = 0;
  n = recv(socketfd_, buf, buf_len, 0);
  // socket出错，比如连接已断开
  if (0 == n) {  // 收到EOF
    Error("Recv(with timeout) failed, received EOF from {}", addr_);
    tracerouteByOrder(addr_);  // 跟踪路由节点
    close(socketfd_);
    socketfd_ = -1;
    return -1;
  }
  // 当前无数据可接收
  if (-1 == n) {
    // 无数据可接收，errno为重试，就对接收动作启用超时。
    if (n == -1 && (errno == EWOULDBLOCK || errno == EINTR)) {
      int tmo_effect = (-1 == tmo_ms) ? timeout_ : tmo_ms;
      int rtn = HandleReadReady(socketfd_, tmo_effect);
      // 超时
      if (-1 == rtn && ETIME == errno) {
        Error("Recv(with timeout) timeout from {}", addr_);
        tracerouteByOrder(addr_);  // 跟踪路由节点
        shutdown(socketfd_, SHUT_RDWR);
        close(socketfd_);
        socketfd_ = -1;
        return -2;
      }
      // 有数据需要读
      if (rtn != -1) {
        n = recv(socketfd_, buf, buf_len, MSG_NOSIGNAL);
        return n;
      }
    }
    Error("Recv(with timeout) failed, errno:{} from {}", errno, addr_);
    tracerouteByOrder(addr_);  // 跟踪路由节点
    shutdown(socketfd_, SHUT_RDWR);
    close(socketfd_);
    socketfd_ = -1;
    return -1;
  }
  return n;
}

int TcpTransfer::HandleReady(int fd, int timeout, int read_ready,
                             int write_ready, int exception_ready) {
  struct pollfd pfd;
  pfd.fd = fd;
  pfd.events = read_ready ? POLLIN : 0;
  if (write_ready) {
    pfd.events |= POLLOUT;
  }
  if (exception_ready) {
    pfd.events = pfd.events | POLLERR | POLLHUP | POLLNVAL;
  }
  pfd.revents = 0;
  int rc = poll(&pfd, 1, timeout);
  switch (rc) {
    case 0:  //  超时TODO(jzhli)
      errno = ETIME;
    case -1:  // 出错
      return -1;
    case 1:  // 有数据
    default:
      return rc;
  }
}

int TcpTransfer::HandleReadReady(int fd, int timeout) {
  return HandleReady(fd, timeout, 1, 0, 0);
}

int TcpTransfer::HandleWriteReady(int fd, int timeout) {
  return HandleReady(fd, timeout, 0, 1, 0);
}

void TcpTransfer::Destroy() { return; }

void TcpTransfer::Reset(const std::string& param) {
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
