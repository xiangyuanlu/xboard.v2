#pragma once
#include "CTC_conf.h"
#include "CTC_indexer.h"
#include "CTC_server.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "src/b_center.h"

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

  void AlarmRuleTest();

  void StorageRuleTest();

  bool GetStdConfig2Ftp();

  bool SetStdConfigFromFtp();

  bool GetHistoryDataFile();

  bool GetFactoryConfig(std::vector<std::string>& filesPath);

  bool SetFactoryConfig(const std::vector<std::string>& filesPath);

 public:
  int Start();
  int Stop();

  const CTCIndexer& GetIndexer() { return m_indexer; }
  const std::unique_ptr<CTCConf>& GetCTCConfig() { return m_cfg; }

 private:
  CTCCenter() = default;

  bool UpdateServerOption(const nlohmann::json& sourceJson);

  bool GetLinkSchema(std::string& result);
  bool GetCommandSchema(std::string& result);
  int ParseRule(const DeviceProxy<std::vector<std::string>>& deviceSpots);

 private:
  std::unique_ptr<CTCConf> m_cfg;

  std::unique_ptr<CTCServer> m_server;  //服务端

  CTCIndexer m_indexer;  //索引器
};
}  // namespace xboard
}  // namespace xbrother