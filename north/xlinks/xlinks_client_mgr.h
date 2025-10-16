#pragma once

#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "xlinks_client.h"
#include "north/util/north_define.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

class xlinksClient;
//负责管理连接
class xlinksClientMgr {
 private:
  // key: id
  std::unordered_map<std::string, std::shared_ptr<xlinksClient>> m_mapAddr2client;
  std::mutex m_mutex;

 public:
  xlinksClientMgr(/* args */);
  ~xlinksClientMgr();

  //添加连接
  bool AddClient(std::shared_ptr<TNorthOption> option);
  //删除连接
  bool DeClient(std::shared_ptr<TNorthOption> option);
  //获取连接
  std::shared_ptr<xlinksClient> GetClient(std::shared_ptr<TNorthOption> option);
  //获取连接
  std::shared_ptr<xlinksClient> GetClient(const std::string& id);
  //获取全部连接
  std::unordered_map<std::string, std::shared_ptr<xlinksClient>>& GetAllClient();
  //清空连接
  void ClearClient();
};

}  // namespace xboard
}  // namespace xbrother

