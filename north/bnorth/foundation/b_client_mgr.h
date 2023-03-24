// 允许多送
#pragma once
#include <mutex>
#include <nlohmann/json.hpp>
#include <unordered_map>

#include "b_client.h"
namespace xbrother {
namespace xboard {

class BClientMgr {
 public:
  BClientMgr();
  ~BClientMgr();

  virtual bool AddClient();

  bool DeleteClient();

  std::shared_ptr<BClient> GetClient();

  std::unordered_map<std::string, std::shared_ptr<BClient>>& GetAllClients();

  void Clear();

 private:
  // id-client映射
  std::unordered_map<std::string, std::shared_ptr<BClient>> m_id2client;
  std::mutex m_mtx;
};
}  // namespace xboard
}  // namespace xbrother
