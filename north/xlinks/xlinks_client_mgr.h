#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "xlinks_client.h"
#include "xlinks_types.h"

namespace xbrother {
namespace xboard {

class xlinksClient;

// xlinks 客户端管理器
class xlinksClientMgr {
 public:
  xlinksClientMgr();
  ~xlinksClientMgr();

  // 添加客户端
  bool AddClient(std::shared_ptr<TNorthOption> option);
  // 删除客户端
  bool DelClient(std::shared_ptr<TNorthOption> option);
  // 获取客户端
  std::shared_ptr<xlinksClient> GetClient(std::shared_ptr<TNorthOption> option);
  std::shared_ptr<xlinksClient> GetClient(const std::string& id);
  // 获取所有客户端
  std::unordered_map<std::string, std::shared_ptr<xlinksClient>>& GetAllClient();
  // 清空所有客户端
  void ClearClient();

 private:
  // key: id, value: client
  std::unordered_map<std::string, std::shared_ptr<xlinksClient>>
      m_mapAddr2client;
  std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother

