#pragma once
#include "CTC_client.h"
#include "CTC_conf.h"
#include "CTC_indexer.h"
#include "CTC_server.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "src/b_center.h"
#include "src/b_client_mgr.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class CTCCenter : public BCenter {
 public:
  static CTCCenter& GetInstance() {
    static CTCCenter instance;
    return instance;
  }
  ~CTCCenter() = default;
  CTCCenter(const CTCCenter&) = delete;
  CTCCenter& operator=(const CTCCenter&) = delete;

  //平台接口，查看CTC.cpp文件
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

  void SetWhiteList(const std::vector<std::string>& whiteList);

  const CTCIndexer& GetIndexer() { return m_indexer; }

  const std::unique_ptr<CTCConf>& GetCTCConfig() { return m_cfg; }

  std::shared_ptr<BClientMgr<CTCClient>> GetClientMgr() { return m_clientMgr; }

  void TimeLoop();

 protected:
  void PushEvent(std::shared_ptr<EventInfo> eventInfo) override;

 private:
  CTCCenter() = default;

  bool InitConfig();

  bool Stop();

  int Release();

  int ParseRule(const DeviceProxy<std::vector<std::string>>& deviceSpots);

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
  std::unique_ptr<CTCConf> m_cfg;

  std::unique_ptr<CTCServer> m_server;                 //服务端
  std::shared_ptr<BClientMgr<CTCClient>> m_clientMgr;  //客户端

  CTCIndexer m_indexer;  //索引器

  std::atomic<bool> m_startFlag;
  std::thread m_loopThread;           // 轮询线程
  std::mutex m_loopMtx;               //轮询状态互斥量
  std::condition_variable m_loopVar;  //轮询状态条件变量
};
}  // namespace xboard
}  // namespace xbrother