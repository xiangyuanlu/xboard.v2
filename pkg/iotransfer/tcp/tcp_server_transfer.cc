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
#include <iostream>

#include "log/log.h"
#ifdef CAKE_INCLUDE_IOTRANSFER
#include "macro.h"
#include "strings/x_split.h"
#include "tcp/tcp_server_transfer.h"
#else
#include "pkg/iotransfer/macro.h"
#include "pkg/iotransfer/tcp/tcp_server_transfer.h"
#include "pkg/util/strings/x_split.h"
#endif

BEGIN_TRANSFER_NAMESPACE
TcpServerTransfer::TcpServerTransfer(uint16_t port, int timeout) : port_(port), timeout_(timeout), max_size_(10000), isStarted_(false) {
  eventBase_ = nullptr;
  server_ = nullptr;
}

TcpServerTransfer::~TcpServerTransfer() {
  Close();
}

int TcpServerTransfer::Connect() {
  //原子变量为false则交换为true；
  bool except_state = false;
  bool new_state = true;
  if (isStarted_.compare_exchange_strong(except_state, new_state)) {
    eventBase_ = std::make_unique<handy::EventBase>();
    server_ = std::make_unique<handy::TcpServer>(eventBase_.get());
    int res = server_->bind("", port_);
    if (res != 0) {
      Debug("tcpServer bind to port {} : {}", port_, std::strerror(errno));
      // 状态变为 false
      isStarted_ = false;
      return -1;
    }

    //连接状态回调
    server_->onConnState([this](const handy::TcpConnPtr& conn) {
      // TODO handy确认异常断开
      // TODO 其他链接状态，日志
      switch (conn->getState()) {
        case handy::TcpConn::State::Connected: {
          this->InsertConn(conn);
          auto d = conn.use_count();
          break;
        }
        case handy::TcpConn::State::Closed:
        case handy::TcpConn::State::Invalid:
        case handy::TcpConn::State::Failed: {
          this->DeleteConn(conn);
          this->clearMessageOfSingleConn(conn->peer_.ip());
          break;
        }
        default:
          break;
      }
      // if (conn->getState() == handy::TcpConn::State::Connected) {
      //   this->InsertConn(conn);
      // } else if (conn->getState() == handy::TcpConn::State::Closed) {
      //   this->DeleteConn(conn);
      // }
    });

    //接收消息回调
    server_->onConnRead([this](const handy::TcpConnPtr& conn) {
      auto& buf = conn->getInput();
      if (!buf.empty()) {
        // std::string data(buf.data(), buf.size());
        std::vector<uint8_t> data(buf.data(), buf.data() + buf.size());
        std::string ip = conn->peer_.ip();
        std::shared_ptr<TcpConnection> conn_struct;
        {
          std::lock_guard<std::mutex> lock_conn(this->connMutex_);
          auto conn_iter = this->connections_.find(ip);
          if (conn_iter == this->connections_.end()) {
            Debug("ip {} donot add to connection pool", ip);
            return;
          }
          conn_struct = conn_iter->second;
        }
        std::shared_ptr<std::deque<uint8_t>> conn_deque = nullptr;
        {
          std::lock_guard<std::mutex> lock_message(this->messageMutex_);
          auto message_iter = this->ip_message_map_.find(ip);
          if (message_iter != this->ip_message_map_.end()) {
            conn_deque = message_iter->second;
          }
        }
        if (conn_deque != nullptr && conn_deque->size() < max_size_) {
          std::unique_lock<std::mutex> lock(conn_struct->deque_mutex);
          conn_deque->insert(conn_deque->end(), data.begin(), data.end());
          lock.unlock();
          conn_struct->read_ready.notify_one();
        } else if (conn_deque == nullptr) {
          std::unique_lock<std::mutex> lock(conn_struct->deque_mutex);
          ip_message_map_[ip] = std::make_shared<std::deque<uint8_t>>(data.begin(), data.end());
          lock.unlock();
          conn_struct->read_ready.notify_one();
        }
      }
      // handy缓冲区不清除会一直保留
      buf.clear();
    });
    isStarted_ = true;
    thread_ = std::thread([this] {
      this->eventBase_->loop();
    });
  }
  return 0;
}

bool TcpServerTransfer::IsConnected() {
  return isStarted_;
}

int TcpServerTransfer::SetSockets() {
  return 0;
}

int TcpServerTransfer::Close() {
  bool except_state = true;
  bool new_state = false;
  // 为保安全主动删除链接，默认也会调用回调删除
  {
    std::lock_guard<std::mutex> guard(connMutex_);
    connections_.clear();
  }
  if (isStarted_.compare_exchange_strong(except_state, new_state)) {
    eventBase_->exit();
    if (thread_.joinable()) {
      thread_.join();
    }
    //解除server监听
    server_ = nullptr;
    eventBase_ = nullptr;
  }
  return 0;
}

int TcpServerTransfer::Send(const char* buf, size_t len) {
  if(0 == len){
    return 0;
  }
  if (!isStarted_) {
    return -1;
  }
  // std::lock_guard<std::mutex> guard(connMutex_);
  // for (const auto& conn : connections_) {
  //   conn->send(buf, len);
  // }
  return 0;
}

int TcpServerTransfer::Flush() {
  if (!IsConnected()) {
    Connect();
  }
  return 0;
}

int TcpServerTransfer::Recv(char* buf, size_t len) {
  std::lock_guard<std::mutex> lock(messageMutex_);
  return 0;
}

int TcpServerTransfer::Recv(char* buf, size_t buf_len, int tmo_ms) {
  std::lock_guard<std::mutex> lock(messageMutex_);

  // if (queue_.size() > 0) {
  //   std::string message = queue_.front();
  //   queue_.pop();
  //   std::memcpy(buf, message.c_str(), message.size());
  //   return message.size();
  // }
  return 0;
}

int TcpServerTransfer::SendWithParam(const std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param) {
  if (!isStarted_) {
    return -1;
  }
  std::lock_guard<std::mutex> lock(connMutex_);
  auto ip = param.find("ip");
  if (ip == param.end()) return -1;
  auto conn_iter = connections_.find(ip->second);
  if (conn_iter == connections_.end()) return -2;
  {
    conn_iter->second->connPtr->send((char*)buf.data(), buf.size());
    return buf.size();
  }
}

int TcpServerTransfer::RecvWithParam(std::vector<uint8_t>& buf, const std::map<std::string, std::string>& param, int tms) {
  if (!isStarted_) {
    return -1;
  }

  auto ip = param.find("ip");
  if (ip == param.end()) return -1;
  auto list_iter = ip_message_map_.find(ip->second);
  if (list_iter == ip_message_map_.end()) return -2;
  auto& list = list_iter->second;
  if (list->size() > 0) {
    std::lock_guard<std::mutex> lock(messageMutex_);
    buf.clear();
    buf.insert(buf.end(), list->begin(), list->end());
    list->clear();
    return buf.size();
  } else {
    std::lock_guard<std::mutex> lock1(connMutex_);
    auto conn_iter = connections_.find(ip->second);
    if (conn_iter == connections_.end())
      return -1;
    std::unique_lock<std::mutex> lock2(messageMutex_);
    if (conn_iter->second->read_ready.wait_for(lock2, std::chrono::milliseconds(tms)) != std::cv_status::timeout) {
      if (list->size() > 0) {
        buf.clear();
        buf.insert(buf.end(), list->begin(), list->end());
        list->clear();
        return buf.size();
      }
    } else {
      //超时
      return -2;
    }
  }
  return 0;
}

void TcpServerTransfer::Reset(const std::string& param) {
  if("cancel" == param || "active" == param){
    return;
  }
  std::unordered_map<std::string, std::string> maps;
  util::SplitStringToMap(param, ";", "=", maps);
  // TODO absl转换
  port_ = atoi(maps["port"].c_str());
  timeout_ = atoi(maps["timeout"].c_str());

  Close();
  Connect();
  return;
}
void TcpServerTransfer::Destroy() { return; }
// TODO 直接用智能指针
void TcpServerTransfer::InsertConn(const handy::TcpConnPtr& conn) {
  std::lock_guard<std::mutex> guard(connMutex_);
  connections_[conn->peer_.ip()] = std::make_shared<TcpConnection>(conn);
}

void TcpServerTransfer::DeleteConn(const handy::TcpConnPtr& conn) {
  std::lock_guard<std::mutex> guard(connMutex_);
  std::string ip = conn->peer_.ip();
  connections_.erase(ip);
}

void TcpServerTransfer::clearMessageOfSingleConn(const std::string& netAddr) {
  std::lock_guard<std::mutex> guard(messageMutex_);
  ip_message_map_.erase(netAddr);
}
END_TRANSFER_NAMESPACE
