// 允许多送;多送时，使用第一个创建的客户端作为VIP客户端，通常资源交互与VIP客户端进行
#pragma once

#include "b_client.h"
namespace xbrother {
namespace xboard {

//客户端管理，直接维护实际的客户端对象，方便拓展
template <class T>
class BClientMgr {
 public:
  BClientMgr(const ClientConf& conf, const std::string& fileDir) : m_clientConf(conf), m_fileDir(fileDir) {}

  virtual ~BClientMgr() = default;

  bool ExistClient(const std::string& id) {
    std::lock_guard<std::mutex> lock(m_mtx);
    return m_id2client.find(id) != m_id2client.end();
  }

  //添加一个客户端。如果是第一个客户端，置为VIP客户端
  bool AddClient(const std::string& id, const nlohmann::json& cfg) {
    auto client = std::make_shared<T>(m_clientConf, m_fileDir + id + "/");
    if (m_id2client.empty()) m_vipID = id;
    client->InitMessageProxy();
    if (!client->UpdateOption(cfg)) return false;
    if (!m_id2client.emplace(id, client).second) return false;
    return true;
  }

  bool UpdateClient(const std::string& id, const nlohmann::json& cfg) {
    auto clientIt = m_id2client.find(id);
    if (clientIt == m_id2client.end()) return false;
    return clientIt->second->UpdateOption(cfg);
  }

  //删除客户端。若该id为VIP客户端的id，重置VIP
  void DeleteClient(const std::string& id) {
    //页面接口,需要删除客户端
    std::lock_guard<std::mutex> lock(m_mtx);
    auto clientIt = m_id2client.find(id);
    if (clientIt == m_id2client.end()) return;
    clientIt->second->Release();
    m_id2client.erase(clientIt);
    if (id == m_vipID) {
      m_vipID = m_id2client.empty() ? "" : m_id2client.begin()->first;
    }
  }

  //获取客户端配置,返回是否有更新
  bool GetClientOption(const std::string& id, nlohmann::json& cfg) {
    std::lock_guard<std::mutex> lock(m_mtx);
    auto clientIt = m_id2client.find(id);
    if (clientIt == m_id2client.end()) return false;
    return clientIt->second->GetOption(cfg);
  }

  std::shared_ptr<T> GetClient(const std::string& id) {
    std::lock_guard<std::mutex> lock(m_mtx);
    auto clientIt = m_id2client.find(id);
    return clientIt != m_id2client.end() ? clientIt->second : nullptr;
  }

  std::shared_ptr<T> GetVIPClient() {
    std::lock_guard<std::mutex> lock(m_mtx);
    auto clientIt = m_id2client.find(m_vipID);
    return clientIt != m_id2client.end() ? clientIt->second : nullptr;
  }

  inline std::map<std::string, std::shared_ptr<T>>& GetAllClients() { return m_id2client; }

  void Clear() {
    //清空是系统行为,不删除目录
    std::lock_guard<std::mutex> lock(m_mtx);
    for (const auto& clientIt : m_id2client) {
      clientIt.second->Stop();
    }
    m_id2client.clear();
  }

  std::size_t ClientNum() { return m_id2client.size(); }

  bool Empty() {
    std::lock_guard<std::mutex> lock(m_mtx);
    return m_id2client.empty();
  }

 protected:
  // id-client映射
  std::map<std::string, std::shared_ptr<T>> m_id2client;
  std::string m_vipID;

  ClientConf m_clientConf;  //客户端服务配置
  //所有客户端文件的根目录，如/xbrother/.../CTCCBNorth/
  //具体的某个客户端使用时，路径上再加上id，如/xbrother/.../CTCCBNorth/xxx/
  std::string m_fileDir;

  std::mutex m_mtx;
};
}  // namespace xboard
}  // namespace xbrother
