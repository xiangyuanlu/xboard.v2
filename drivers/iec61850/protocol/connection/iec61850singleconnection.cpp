#include "iec61850singleconnection.h"

#include <thread>

#include "../iec61850_board.h"

#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/time.h>
#include <netdb.h>
#include <cerrno>

class Ping {
private:
    int sockfd;
    struct sockaddr_in dest_addr;
    
    // ICMP包头校验和计算
    unsigned short checksum(void *b, int len) {
        unsigned short *buf = (unsigned short *)b;
        unsigned int sum = 0;
        unsigned short result;
        
        for (sum = 0; len > 1; len -= 2) {
            sum += *buf++;
        }
        if (len == 1) {
            sum += *(unsigned char *)buf;
        }
        sum = (sum >> 16) + (sum & 0xFFFF);
        sum += (sum >> 16);
        result = ~sum;
        return result;
    }
    
    // 填充ICMP包
    void fill_icmp_packet(struct icmphdr *icmp_hdr, int seq) {
        icmp_hdr->type = ICMP_ECHO;
        icmp_hdr->code = 0;
        icmp_hdr->un.echo.id = getpid();
        icmp_hdr->un.echo.sequence = seq;
        icmp_hdr->checksum = 0;
        icmp_hdr->checksum = checksum((unsigned short *)icmp_hdr, sizeof(struct icmphdr));
    }
    
    // 计算时间差（毫秒）
    double time_diff(struct timeval *start, struct timeval *end) {
        return (end->tv_sec - start->tv_sec) * 1000.0 + 
               (end->tv_usec - start->tv_usec) / 1000.0;
    }

public:
    Ping() : sockfd(-1) {
        memset(&dest_addr, 0, sizeof(dest_addr));
    }
    
    ~Ping() {
        if (sockfd != -1) {
            close(sockfd);
        }
    }
    
    // 解析主机名
    bool resolve_host(const std::string& hostname) {
        struct hostent *host = gethostbyname(hostname.c_str());
        if (!host) {
            Debug("Error: Could not resolve hostname: {}", hostname);
            return false;
        }
        
        dest_addr.sin_family = AF_INET;
        dest_addr.sin_addr = *((struct in_addr *)host->h_addr);
        return true;
    }
    
    // 设置目标IP地址
    bool set_destination(const std::string& ip) {
        if (inet_pton(AF_INET, ip.c_str(), &dest_addr.sin_addr) <= 0) {
            Debug("Error: Invalid IP address: {}", ip);
            return false;
        }
        dest_addr.sin_family = AF_INET;
        return true;
    }
    
    // 初始化ping套接字
    bool init() {
        sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
        if (sockfd < 0) {
            if (errno == EPERM) {
                Debug("Error: Permission denied. Need root privileges to create raw socket.");
            } else {
                Debug("Error: Could not create socket: {}", strerror(errno));
            }
            return false;
        }
        
        // 设置接收超时
        struct timeval timeout;
        timeout.tv_sec = 0;        // 0 秒
        timeout.tv_usec = 200000;  // 200,000 微秒 = 200 毫秒
        if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
            Debug("Error: Could not set socket timeout: {}", strerror(errno));
            close(sockfd);
            sockfd = -1;
            return false;
        }
        
        return true;
    }
    
    // 发送单个ping包
    bool send_ping(int seq) {
        char packet[sizeof(struct icmphdr)];
        struct icmphdr *icmp_hdr = (struct icmphdr *)packet;
        
        fill_icmp_packet(icmp_hdr, seq);
        
        if (sendto(sockfd, packet, sizeof(packet), 0, 
                  (struct sockaddr *)&dest_addr, sizeof(dest_addr)) <= 0) {
            Debug( "Error: Send failed: {}", strerror(errno));
            return false;
        }
        
        return true;
    }
    
    // 接收ping回复
    bool receive_ping(int seq, double& rtt) {
        char recv_packet[1024];
        struct sockaddr_in from_addr;
        socklen_t from_len = sizeof(from_addr);
        struct timeval start_time, end_time;
        
        gettimeofday(&start_time, nullptr);
        
        ssize_t recv_len = recvfrom(sockfd, recv_packet, sizeof(recv_packet), 0,
                                   (struct sockaddr *)&from_addr, &from_len);
        
        if (recv_len < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
              Debug("Request timeout for icmp_seq {}" , seq);
            } else {
              Debug("Error: Receive failed: {}", strerror(errno));
            }
            return false;
        }
        
        gettimeofday(&end_time, nullptr);
        rtt = time_diff(&start_time, &end_time);
        
        // 解析IP头
        struct iphdr *ip_hdr = (struct iphdr *)recv_packet;
        int ip_header_len = ip_hdr->ihl * 4;
        
        // 解析ICMP头
        struct icmphdr *icmp_reply = (struct icmphdr *)(recv_packet + ip_header_len);
        
        if (icmp_reply->type == ICMP_ECHOREPLY && 
            icmp_reply->un.echo.id == getpid() && 
            icmp_reply->un.echo.sequence == seq) {
            return true;
        }
        
        return false;
    }
    
    // 执行ping操作
    bool ping(const std::string& target, int count = 4) {
        // 判断目标是IP还是主机名
        if (!set_destination(target)) {
            if (!resolve_host(target)) {
                return false;
            }
        }
        
        if (!init()) {
            return false;
        }
        
        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &dest_addr.sin_addr, ip_str, sizeof(ip_str));
        Debug("PING {}", target);
        int success_count = 0;
        double total_rtt = 0.0;
        double min_rtt = 10000.0;
        double max_rtt = 0.0;
        
        for (int i = 1; i <= count; i++) {
            if (!send_ping(i)) {
                continue;
            }
            
            double rtt;
            if (receive_ping(i, rtt)) {
                Debug("Reply from {}: bytes=32 seq={} time={} ms", ip_str, i, rtt);
                success_count++;
                total_rtt += rtt;
                if (rtt < min_rtt) min_rtt = rtt;
                if (rtt > max_rtt) max_rtt = rtt;
            }
            
            usleep(100000); // 100ms = 100,000 微秒
        }

        Debug("------ {} ping statistics ---\n {} packets transmitted, {} received, {}% packet loss", target, count, success_count, (count - success_count) * 100 / count);

        Debug("rtt min/avg/max = {} / {} / {}", min_rtt,  total_rtt / success_count, max_rtt);
        if (success_count < count / 2) {
            return false;
        }
        return true;
    }
};

IEC61850Singleconnection::IEC61850Singleconnection(std::shared_ptr<NetParam> net) {
  this->terminalflag = true;
  ConnA = IedConnection_create();
  netParam = net;
}

IEC61850Singleconnection::~IEC61850Singleconnection() {
  setTerminalFlag(false);
  is_close = 1;
  RunningConn = nullptr;
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  Info("iec61850 connection exit");
}

bool IEC61850Singleconnection::exit() {
  setTerminalFlag(false);
  is_close = 1;
  RunningConn = nullptr;
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  Info("iec61850 connection exit");
  return true;
}

 void IEC61850Singleconnection::testConnect() {
    Ping pinger;
    if (!pinger.ping(netParam->IPA, 3)) {
      Debug("test failed host {}", netParam->IPA);
      std::lock_guard<std::mutex> lock(this->statMu);
      failNUm++;
      if (failNUm >= 3) {
        netstate = false;
      }
    } else {
      Debug("test success host {}", netParam->IPA);
      std::lock_guard<std::mutex> lock(this->statMu);
      netstate = true;
      failNUm = 0;
    }
 }

// TODO: 负责重新连接
void IEC61850Singleconnection::ConnectionRecoverer() {
  IedClientError err;
  bool reconnected;
  auto temModel = model_.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;
  while (1) {
    testConnect();
    {
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto reportpool = std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        //报告业务没起来则拉起，部分报告使能失败由业务线程自己拉起
        if (!reportpool->isRun() && available()) reportpool->restart();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }

    reconnected = false;
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      std::unique_lock<std::mutex> lock(this->mu_cv);

      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        Info("board {} connection exit",
             temBoard->board_info_->resource_id);
        return;
      }
    }
    if (this->is_close == 1) return;

    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);

    //连接断开切换状态
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED || !available()) {
      temBoard->status_.virDevInterrupt();
      //切换报告控制块使能状态
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto business =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (business != nullptr) business->setEnableStatus(false);
        business->lastTime = 0;
      }
      // 主动关闭更快恢复
      if (IedConnection_getState(this->ConnA) == IED_STATE_CONNECTED) {
        IedConnection_close(ConnA);
      }
    }

    // 尝试重联
    while (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED || !available()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
      testConnect();
      //处于恢复过程也要判断是否被主动关闭
      if (this->is_close == 1) return;
      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        return;
      }
      //连接断开，尝试重连
      if (available()) {
        IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(), netParam->port);
        if (err == IedClientError::IED_ERROR_OK) {
          reconnected = true;
          {
            std::lock_guard<std::mutex>lock(this->statMu);
            netstate = true;
            failNUm = 0;
          }
        }
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    if (reconnected) {
      //通信状态切为正常
      temBoard->status_.virDevNormal();

      for (auto& par : temModel->businessPool) {
        par.second->restart();
      }
    }
  }
}

IedClientError IEC61850Singleconnection::Connect() {
  IedClientError err;

  std::cout << "ip1:" << netParam->IPA.c_str() << " " << netParam->port << std::endl;
  Info("ip1: {} ,port:{} connect", netParam->IPA, netParam->port);
  {
    std::lock_guard<std::mutex> lg(mu);
    IedConnection_connect(ConnA, &err, netParam->IPA.c_str(), netParam->port);
  }

  this->TcpRecoverer =
      std::thread(&IEC61850Singleconnection::ConnectionRecoverer, this);
  RunningConn = ConnA;
  RunningIP = netParam->IPA;
  is_close = 0;

  auto temBoard = model_.lock()->board.lock();
  if (err != IED_ERROR_OK) {
    if (temBoard != nullptr)
      Error("board {} connect failed!", temBoard->board_info_->resource_id);
    else
      Error("board connect failed!");
    return err;
  }

  return IED_ERROR_OK;
}
bool IEC61850Singleconnection::netOk() {
  std::lock_guard<std::mutex> lock(this->statMu);
  return netstate;
}

bool IEC61850Singleconnection::available() {
  if (this->GetRunningConn() == nullptr) return false;
  if (!netOk())
    return false;
  return true;
}

void IEC61850Singleconnection::Close() {
  is_close = 1;
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_close(ConnA);
}

IedConnection IEC61850Singleconnection::GetConnection() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

IedConnection IEC61850Singleconnection::GetRunningConn() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

std::string IEC61850Singleconnection::GetRunningIP() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningIP;
}

void IEC61850Singleconnection::setTerminalFlag(bool i) {
  {
    std::lock_guard<std::mutex> guard(mu_terminalflag);
    terminalflag = i;
  }
  // {
  //   std::lock_guard<std::mutex> guard_mu(mu_cv);
  //   cv.notify_all();
  // }
}

bool IEC61850Singleconnection::getTerminalFlag() {
  std::lock_guard<std::mutex> guard(mu_terminalflag);
  return terminalflag;
}
