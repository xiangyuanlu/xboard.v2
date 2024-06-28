#pragma once

#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "nats_client.h"
#include "north/util/north_define.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

class NatsClient;
class NatsClientMgr {
 private:
  std::unordered_map<std::string, std::shared_ptr<NatsClient>> m_mapAddr2client;
  std::mutex m_mutex;

 public:
  NatsClientMgr(/* args */);
  ~NatsClientMgr();

  //添加连接
  bool AddClient(std::shared_ptr<TNorthOption> option);
  //删除连接
  bool DeClient(std::shared_ptr<TNorthOption> option);
  //获取连接
  std::shared_ptr<NatsClient> GetClient(std::shared_ptr<TNorthOption> option);
  //获取全部连接
  std::unordered_map<std::string, std::shared_ptr<NatsClient>>& GetAllClient();
  //清空连接
  void ClearClient();
};

}  // namespace xboard
}  // namespace xbrother
