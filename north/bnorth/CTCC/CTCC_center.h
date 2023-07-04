#pragma once
#include "CTCC_client.h"
#include "CTCC_conf.h"
#include "CTCC_indexer.h"
#include "CTCC_server.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "src/b_center.h"
#include "src/b_client_mgr.h"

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

  std::shared_ptr<BClientMgr<CTCCClient>> GetClientMgr() { return m_clientMgr; }

  void TimeLoop();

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

  void UploadUnreportedAlarms();

 private:
  std::unique_ptr<CTCCConf> m_cfg;

  std::unique_ptr<CTCCServer> m_server;                 //服务端
  std::shared_ptr<BClientMgr<CTCCClient>> m_clientMgr;  //客户端

  CTCCIndexer m_indexer;  //索引器

  std::atomic<bool> m_startFlag;
  std::atomic<bool> initialized{false};  //已初始化的 PS：分段初始化，以减少不必要的卡顿
  std::thread m_loopThread;              // 轮询线程
  std::mutex m_loopMtx;                  //轮询状态互斥量
  std::condition_variable m_loopVar;     //轮询状态条件变量
};
}  // namespace xboard
}  // namespace xbrother