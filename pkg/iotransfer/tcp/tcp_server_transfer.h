

#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>

#include <condition_variable>
#include <deque>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>

#include "third_party/handy/handy/handy.h"
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "base/transfer.h"
#include "macro.h"
#else
#include "pkg/iotransfer/base/transfer.h"
#include "pkg/iotransfer/macro.h"
#endif

BEGIN_TRANSFER_NAMESPACE

class TcpServerTransfer : public ITransfer {
  public:
   struct TcpConnection {
     handy::TcpConnPtr connPtr;
     std::condition_variable read_ready;
     TcpConnection() {
       connPtr = nullptr;
     }
     TcpConnection(const TcpConnection& tcpConn) {
       connPtr = tcpConn.connPtr;
     }
     TcpConnection& operator=(const TcpConnection& tcpConn) {
       connPtr = tcpConn.connPtr;
       return *this;
     }
   };

   TcpServerTransfer(uint16_t port, int timeout = 1000);
   virtual ~TcpServerTransfer();

   // ITransfer接口的TCP方式实现
   int Connect();
   int Close();
   int Send(const char* buf, size_t len);
   int Recv(char* buf, size_t len);
   int Recv(char* buf, size_t buf_len, int tmo_ms);
   int SendWithParam(const std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param);
   int RecvWithParam(std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param, int tms = 0);
   int Flush();
   void Destroy();
   bool IsConnected();

   void Reset(const std::string& param);

   void InsertConn(const handy::TcpConnPtr& conn);
   void DeleteConn(const handy::TcpConnPtr& conn);

  private:
   // 设置TCP为非阻塞，NODEALY、NOLIGER
   int SetSockets();

  private:
   int16_t port_;  // 服务端端口

   int timeout_;  // 读写数据超时时间

   std::unordered_map<std::string, std::deque<uint8_t>> ip_message_map_;  //数据队列

   size_t max_size_;

   std::atomic<bool> isStarted_;  // server启动标识

   std::mutex messageMutex_;                                     //队列锁
   std::mutex connMutex_;                                        //连接锁
   std::thread thread_;                                          //监听线程
   std::unique_ptr<handy::EventBase> eventBase_;                 //事件分发器实例
   std::unique_ptr<handy::TcpServer> server_;                    // tcpserver实例
   std::unordered_map<std::string, TcpConnection> connections_;  //动态连接池
};

END_TRANSFER_NAMESPACE
