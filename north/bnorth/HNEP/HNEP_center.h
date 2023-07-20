#pragma once
#include "HNEP_client_center.h"
#include "HNEP_conf.h"
#include "HNEP_indexer.h"
// #include "HNEP_server.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "src/b_center.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class HNEPCenter : public BCenter {
 public:
  static HNEPCenter& GetInstance() {
    static HNEPCenter instance;
    return instance;
  }
  ~HNEPCenter() = default;
  HNEPCenter(const HNEPCenter&) = delete;
  HNEPCenter& operator=(const HNEPCenter&) = delete;

  //平台接口，查看HNEP.cpp文件
  int InitNorth(INorthPlatform* pl);
  int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);

 public:
  bool Control(const std::string& resourceID, const std::string& sValue, std::string& errResult);

  // const HNEPIndexer& GetIndexer() { return m_indexer; }

  const std::unique_ptr<HNEPConf>& GetHNEPConfig() { return m_cfg; }

  std::shared_ptr<HNEPClientCenter> GetClientMgr() { return m_clientMgr; }

 protected:
  void PushEvent(std::shared_ptr<EventInfo> eventInfo) override;

 private:
  HNEPCenter() = default;

  bool InitConfig();

  void InitResource();

  bool Stop();

  int Release();

  bool UpdateGlobalOption(const nlohmann::json& optionJson);

  bool GetFixedOption(nlohmann::json& optionJson);

  bool GetGlobalOption(nlohmann::json& optionJson);

  bool SetDynamicOption(const XnorthOption& northOption, std::string& result);

  bool CheckUploadedFile(const XnorthOption& northOption, std::string& result);

  int GetCfgFileContent(const std::string& fileName, std::string& result);

  void GetClientOptions(std::string& result);

  void GetDebugConfig(std::string& result);

 private:
  std::unique_ptr<HNEPConf> m_cfg;

  // std::unique_ptr<HNEPServer> m_server;           //服务端
  std::shared_ptr<HNEPClientCenter> m_clientMgr;  //客户端

  // HNEPIndexer m_indexer;  //索引器

  std::atomic<bool> initialized{false};  //已初始化的 PS：分段初始化，以减少不必要的卡顿
};
}  // namespace xboard
}  // namespace xbrother