/*
 * @Description: transfer的TCP实现，实现TCP客户端，实现ITransfer的公开接口
 * @Author: your name
 * @LastEditors: Please set LastEditors
 * @Date: 2019-05-24 10:20:56
 * @LastEditTime: 2019-06-10 14:47:12
 */

#pragma once

#include <stdint.h>

#include <string>

#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

BEGIN_TRANSFER_NAMESPACE

class TcpTransfer : public ITransfer {
  public:
  TcpTransfer(const char* addr, uint16_t port, int timeout = 1000);
  virtual ~TcpTransfer();

  // ITransfer接口的TCP方式实现
  int Connect();
  int Close();
  int Send(const char* buf, size_t len);
  int Recv(char* buf, size_t len);
  int Recv(char* buf, size_t buf_len, int tmo_ms);
  int Flush();
  void Destroy();
  bool IsConnected();

  void Reset(const std::string& param);

  private:
  // 设置TCP为非阻塞，NODEALY、NOLIGER
  int SetSockOptions();

  // 执行异步connect，并根据超时时间返回
  int ConnectNonb();
  //重连操作
  bool isConnectd();

  // TODO(jzhli) 转成公共函数
  int HandleReady(int fd, int timeout, int read_ready, int write_ready, int exception_ready);
  int HandleReadReady(int fd, int timeout);
  int HandleWriteReady(int fd, int timeout);

  private:
  // TCP服务器的IP地址，暂不支持域名
  char addr_[MAX_NAME];
  
  // 双IP模式：主地址和从地址
  char master_addr_[MAX_NAME];
  char slave_addr_[MAX_NAME];
  
  // 是否启用双socket模式
  bool dual_mode_;
  
  // 当前使用主socket还是从socket
  bool use_master_;

  // 服务端端口
  int16_t port_;

  // 读写数据超时时间
  int timeout_;

  // socket文件句柄（单模式）
  int socketfd_;
  
  // 双socket模式的文件句柄
  int socketfd_master_;
  int socketfd_slave_;
  
  // eventfd 用于中断 poll
  int eventfd_;
  std::atomic<bool> t_cancel_ = false;
  bool lastSendOk_ = true;
  
  // 辅助函数：连接到指定地址
  int ConnectToAddr(const char* addr, int& sockfd);
  
  // 获取当前活跃的socket
  int GetActiveSocket() const;
  
  // 设置socket选项的辅助函数
  int SetSockOptionsForFd(int sockfd);
};

END_TRANSFER_NAMESPACE
