#pragma once

#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "libiec61850/libiec61850_common_api.h"

#include "iec_61850_server.h"
#include "north_define.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

class IecServerMgr {
 private:
  //std::unordered_map<std::string, std::shared_ptr<IecServer>> m_mapAddr2server;
  std::mutex m_mutex;

 public:
  IecServerMgr(/* args */);
  ~IecServerMgr();

  //添加连接
  bool AddServer(std::shared_ptr<TNorthOption> option);
  //删除连接
  bool DeServer(std::shared_ptr<TNorthOption> option);
  //获取连接
  //std::shared_ptr<IecServer> GetServer(std::shared_ptr<TNorthOption> option);
  //IecServer* GetServer();
  //获取全部连接
  //std::unordered_map<std::string, std::shared_ptr<IecServer>>& GetAllServer();
  //清空连接
  void ClearServer();
};

}  // namespace xboard
}  // namespace xbrother
