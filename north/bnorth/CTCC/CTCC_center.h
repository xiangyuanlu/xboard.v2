#pragma once
#include "CTCC_client_center.h"
#include "CTCC_conf.h"
#include "CTCC_indexer.h"
#include "CTCC_rule_center.h"
#include "CTCC_server.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "src/b_center.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class CTCCCenter : public BCenter {
 public:
  static CTCCCenter& GetInstance() {
    static CTCCCenter instance;
    return instance;
  }
  ~CTCCCenter() = default;
  CTCCCenter(const CTCCCenter&) = delete;
  CTCCCenter& operator=(const CTCCCenter&) = delete;

  //平台接口，查看CTCC.cpp文件
  int InitNorth(INorthPlatform* pl);
  int UpdateOption(const XnorthOption& option);
  int RefreshOption(const XnorthOption& option);
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);

 public:
  bool GetStdConfig2Ftp();

  bool SetStdConfigFromFtp();

  bool GetHistoryDataFile();

  bool GetFactoryConfig(std::vector<std::string>& filesPath);

  bool SetFactoryConfig(const std::vector<std::string>& filesPath);

  bool Control(const std::string& resourceID, const std::string& sValue, std::string& errResult);

  void SetWhiteList(const std::vector<std::string>& whiteList) { m_server->SetWhiteList(whiteList); }

  const CTCCIndexer& GetIndexer() { return m_indexer; }

  const std::unique_ptr<CTCCConf>& GetCTCCConfig() { return m_cfg; }

  std::shared_ptr<CTCCClientCenter> GetClientMgr() { return m_clientMgr; }
  std::shared_ptr<CTCCRuleDataMgr> GetRuleDataMgr(){return m_ruleMgr;}

 protected:
  void PushEvent(std::shared_ptr<EventInfo> eventInfo) override;

 private:
  CTCCCenter() = default;

  bool InitConfig();

  void InitResource();

  bool Stop();

  int Release();

  int ParseRule(const DeviceProxy<std::vector<std::string>>& deviceSpots);

  void ClearRule();

  void FinishParse(size_t count);

  bool UpdateGlobalOption(const nlohmann::json& optionJson);

  bool GetFixedOption(nlohmann::json& optionJson);

  bool GetGlobalOption(nlohmann::json& optionJson);

  bool SetDynamicOption(const XnorthOption& northOption, std::string& result);

  bool CheckUploadedFile(const XnorthOption& northOption, std::string& result);

  int GetCfgFileContent(const std::string& fileName, std::string& result);

  void GetClientOptions(std::string& result);

  void GetDebugConfig(std::string& result);

  std::shared_ptr<TAlarmInfo> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo);

 private:
  std::unique_ptr<CTCCConf> m_cfg;

  std::unique_ptr<CTCCServer> m_server;           //服务端
  std::shared_ptr<CTCCClientCenter> m_clientMgr;  //客户端
  std::shared_ptr<CTCCRuleDataMgr> m_ruleMgr;     //告警、存储规则管理

  CTCCIndexer m_indexer;  //索引器

  std::atomic<bool> initialized{false};  //已初始化的 PS：分段初始化，以减少不必要的卡顿
};
}  // namespace xboard
}  // namespace xbrother