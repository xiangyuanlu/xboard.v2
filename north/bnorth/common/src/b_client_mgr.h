// 允许多送;多送时，使用第一个创建的客户端作为VIP客户端，通常资源交互与VIP客户端进行
#pragma once

#include "b_client.h"
namespace xbrother {
namespace xboard {

class BClientMgr {
 public:
  BClientMgr(const ClientConf& conf, const std::string& fileDir) : m_clientConf(conf), m_fileDir(fileDir) {}

  virtual ~BClientMgr() = default;

  //添加一个客户端。如果是第一个客户端，置为VIP客户端
  template <class T>
  bool AddClient(const std::string& id, const nlohmann::json& cfg) {
    auto client = std::make_shared<T>(m_clientConf, m_fileDir + id + "/");
    if (m_id2client.empty()) m_vipID = id;
    client->InitMessageProxy();
    if (!client->UpdateOption(cfg)) return false;
    if (!m_id2client.emplace(id, client).second) return false;
    return true;
  }

  bool UpdateClient(const std::string& id, const nlohmann::json& cfg);

  void DeleteClient(const std::string& id);

  bool GetClientOption(const std::string& id, nlohmann::json& cfg);

  std::shared_ptr<BClient> GetClient(const std::string& id);

  std::shared_ptr<BClient> GetVIPClient();

  inline std::map<std::string, std::shared_ptr<BClient>>& GetAllClients() { return m_id2client; }

  void Clear();

  bool Empty();

 protected:
  // id-client映射
  std::map<std::string, std::shared_ptr<BClient>> m_id2client;
  std::string m_vipID;

  ClientConf m_clientConf;  //客户端服务配置
  //所有客户端文件的根目录，如/xbrother/.../CTCBNorth/
  //具体的某个客户端使用时，路径上再加上id，如/xbrother/.../CTCBNorth/xxx/
  std::string m_fileDir;

  std::mutex m_mtx;
};
}  // namespace xboard
}  // namespace xbrother
