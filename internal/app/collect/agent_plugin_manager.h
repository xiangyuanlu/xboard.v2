#pragma once

#include <unordered_map>

#include "internal/app/collect/agent_plugin.h"
#include "internal/pkg/config/agentsconf.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <mutex>
#endif

namespace xbrother {
namespace xboard {

class AgentPluginManager {
  public:
  AgentPluginManager();

  ~AgentPluginManager();

  //初始化采集插件管理器
  //--agentsConfFile采集代理基础配置（名称、协议、插件文件等）
  //--protocolPath和pluginPath分别是协议和插件目录
  int Init(const std::string &agentsConfFile, const std::string &protocolPath, const std::string &alpProtocolPath, const std::string &pluginPath);

  //根据采集代理名创建采集代理
  //--agentName采集代理名称
  //--agent返回的采集代理
  int CreateAgent(const std::string &agentName, std::shared_ptr<Agent> &agent);

  //根据协议找到采集代理名
  //--protocolName协议名称
  //--agentName采集代理名称
  int GetAgentName(const std::string &protocolName, std::string &agentName);

  int DeleteProtoToAgentCache(const std::string &protocolName);
  //根据采集代理名找到对应的采集代理配置
  //--agentName采集代理名称
  AgentConf *GetAgentConf(const std::string &agentName);

  private:
  std::shared_ptr<AgentsConf> cfg_;                                               // agents配置
  std::unordered_map<std::string, int> agentToAgentsConfIndex;                    //采集代理名与AgentsConf索引映射
  std::string protocol_path_;                                                     //协议路径
  std::string alpProtocol_path_;                                                  //新协议文件路径
  std::string plugin_path_;                                                       //插件路径
  std::string agentsConf_path_;                                                   // agents路径
  std::unordered_map<std::string, std::string> protoToAgent_;                     //协议与采集代理名映射
  std::unordered_map<std::string, std::shared_ptr<IAgentPlugin>> agentToPlugin_;  //采集代理名与插件映射
#ifdef LIBGO
  co_mutex protoToAgentLock_, agentToPluginLock_;  //上面两个映射互斥锁
#else
  std::mutex protoToAgentLock_, agentToPluginLock_;  //上面两个映射互斥锁
#endif

  //根据采集代理名初始化并加载采集代理插件
  int initPlugin(const std::string &agentName, std::shared_ptr<IAgentPlugin> &plugin);
};

}  // namespace xboard
}  // namespace xbrother
