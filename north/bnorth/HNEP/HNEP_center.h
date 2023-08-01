#pragma once
#include "HNEP_context.h"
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
  HNEPContext* Context() { return &m_context; }

  bool Control(const std::string& resourceID, const std::string& sValue, std::string& errResult);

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
  HNEPContext m_context;                           //模块上下文
  std::unique_ptr<HNEPConf> m_cfg;                 //全局参数配置
  std::shared_ptr<HNEPResourceMgr> m_resourceMgr;  //资源
  std::unique_ptr<HNEPServer> m_server;            //服务端
  std::unique_ptr<HNEPClientCenter> m_clientMgr;   //客户端
  // std::unique_ptr<HNEPRuleDataMgr> m_ruleMgr;      //告警、存储规则管理

  std::atomic<bool> initialized{false};  //已初始化的 PS：分段初始化，以减少不必要的卡顿
};
}  // namespace xboard
}  // namespace xbrother