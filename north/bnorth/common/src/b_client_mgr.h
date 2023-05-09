// 允许多送;多送时，使用第一个创建的客户端作为VIP客户端，通常资源交互与VIP客户端进行
#pragma once

#include "b_client.h"
namespace xbrother {
namespace xboard {

class BClientMgr {
 public:
  BClientMgr(const ClientConf& clientConf);

  virtual ~BClientMgr() = default;

  //添加一个客户端。如果是第一个客户端，置为VIP客户端
  virtual bool AddClient(const std::string& id, const nlohmann::json& cfg) = 0;

  virtual bool UpdateClient(const std::string& id, const nlohmann::json& cfg) = 0;

  bool UpdateOption(const std::string& inputTemp, const std::string& outputTemp);

  void DeleteClient(const std::string& id);

  std::shared_ptr<BClient> GetClient(const std::string& id);

  std::shared_ptr<BClient> GetVIPClient();

  inline std::map<std::string, std::shared_ptr<BClient>>& GetAllClients() { return m_id2client; }

  void Clear();

  bool Empty();

 protected:
  // id-client映射
  std::map<std::string, std::shared_ptr<BClient>> m_id2client;
  std::string m_vipID;

  std::shared_ptr<SoapTemplate> m_inputTemplate;
  std::shared_ptr<SoapTemplate> m_outputTemplate;

  ClientConf m_clientConf;  //客户端服务配置

  std::mutex m_mtx;
};
}  // namespace xboard
}  // namespace xbrother
