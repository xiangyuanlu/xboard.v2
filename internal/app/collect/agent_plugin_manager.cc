#include "internal/app/collect/agent_plugin_manager.h"

#include <dlfcn.h>

#include "configs/config_json.h"
#include "internal/app/collect/agent_plugin_so.h"
#include "internal/pkg/config/protocolconf.h"
#include "internal/pkg/env/env.h"
#include "log/log.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

AgentPluginManager::AgentPluginManager() {}

AgentPluginManager::~AgentPluginManager() {}

int AgentPluginManager::Init(const std::string &agentsConfFile, const std::string &protocolPath, const std::string &alpProtocolPath,
                             const std::string &pluginPath) {
  //根据环境配置组合生成agents配置
  xbrother::EnvVar::GetInstance()->CombineConf<AgentsConf>(agentsConfFile, agents_json, cfg_);

  //从agents配置文件构建协议与采集代理名映射
  int index = 0;
  for (auto i = cfg_->agents.begin(); i != cfg_->agents.end(); i++, index++) {
    if (i->name.empty()) continue;
    agentToAgentsConfIndex[i->name] = index;
    for (auto j = i->protocols.begin(); j != i->protocols.end(); j++) {
      protoToAgentLock_.lock();
      protoToAgent_[*j] = i->name;
      protoToAgentLock_.unlock();
    }
  }
  agentsConf_path_ = agentsConfFile;
  protocol_path_ = protocolPath;
  alpProtocol_path_ = alpProtocolPath;
  plugin_path_ = pluginPath;
  return SUCCESS_X;
}

int AgentPluginManager::CreateAgent(const std::string &agentName, std::shared_ptr<Agent> &agent) {
  //根据采集代理名查找采集插件
  bool findPlugin = false;
  std::shared_ptr<IAgentPlugin> plugin;
  agentToPluginLock_.lock();
  auto it = agentToPlugin_.find(agentName);
  if (it != agentToPlugin_.end()) {
    findPlugin = true;
    plugin = it->second;
  }
  agentToPluginLock_.unlock();

  //如果没找到，则初始化采集插件
  int ret = 0;
  if (!findPlugin) {
    ret = initPlugin(agentName, plugin);
    if (ret != SUCCESS_X) {
      Error("initPlugin agentName:{} failed:{}", agentName, getErrMsg(ret));
      return ret;
    }

    agentToPluginLock_.lock();
    agentToPlugin_[agentName] = plugin;
    agentToPluginLock_.unlock();
  }

  //检查采集插件是否为空
  if (plugin == nullptr) {
    Error("agentName:{} plugin is null", agentName);
    return NOT_EXIST_ERROR;
  }

  //创建采集代理
  return plugin->CreateAgent(agent);
}

int AgentPluginManager::GetAgentName(const std::string &protocolName, std::string &agentName) {
  //查找协议与采集代理名映射，找到则返回
  {
#ifdef LIBGO
    std::lock_guard<co_mutex> lock(protoToAgentLock_);
#else
    std::lock_guard<std::mutex> lock(protoToAgentLock_);
#endif
    auto it = protoToAgent_.find(protocolName);
    if (it != protoToAgent_.end()) {
      agentName = it->second;
      return SUCCESS_X;
    }
  }

  //如果没找到，则解析对应的协议文件，找到采集代理名
  //旧协议文件路径
  std::string protocolFile = protocol_path_ + "/" + protocolName + ".json";

  if (access(protocolFile.c_str(), F_OK) == 0) {
    auto cfg = std::make_shared<xbrother::ProtocolConf>();
    try {
      xpack::json::decode_file(protocolFile, *cfg);
      if (cfg->agent.empty()) {
        Error("decode protocol file  error, {}", protocolFile);
        return FORMAT_ERROR;
      }
      agentName = cfg->agent;
    } catch (const std::exception &e) {
      Error("protocol:{} json file does not exist or  json format is wrong:{}",
            protocolFile, e.what());
      return FORMAT_ERROR;
    }
  } else {
    //新协议文件路径
    std::string alpProtocolFile = alpProtocol_path_ + "/" + protocolName + "/alp-driver.json";
    auto cfg_alp = std::make_shared<xbrother::AlpProtocolConf>();

    try {
      xpack::json::decode_file(alpProtocolFile, *cfg_alp);
      if (cfg_alp->tlpDriverName.empty()) {
        Error("protocol:{} cfg_alp tlpDriverName driver name is empty", alpProtocolFile);
        auto cfg_alp2 = std::make_shared<xbrother::AlpProtocolConf2>();
        try{
          xpack::json::decode_file(alpProtocolFile, *cfg_alp2);
          if(cfg_alp2->tlp_driver_name.empty()){
            Error("protocol:{} cfg_alp tlp_driver_name driver name is empty", alpProtocolFile);
            return FORMAT_ERROR;
          }
          agentName = cfg_alp2->tlp_driver_name;
        }catch (const std::exception &e) {
          Error("protocol:{} json file does not exist or  json format is wrong:{}",
            alpProtocolFile, e.what());
          return FORMAT_ERROR;
        }
      } else {
        agentName = cfg_alp->tlpDriverName;
      }
    } catch (const std::exception &e) {
      Error("protocol:{} json file does not exist or  json format is wrong:{}",
            alpProtocolFile, e.what());
      return FORMAT_ERROR;
    }
  }

  //更新协议与采集代理名映射
  protoToAgentLock_.lock();
  protoToAgent_[protocolName] = agentName;
  protoToAgentLock_.unlock();
  return SUCCESS_X;
}

AgentConf *AgentPluginManager::GetAgentConf(const std::string &agentName) {
  auto it = agentToAgentsConfIndex.find(agentName);

  if (it == agentToAgentsConfIndex.end()) {
    //更新缓存
    cfg_ = nullptr;
    xbrother::EnvVar::GetInstance()->CombineConf<AgentsConf>(agentsConf_path_, agents_json, cfg_);
    //从agents配置文件构建协议与采集代理名映射
    int index = 0;
    for (auto i = cfg_->agents.begin(); i != cfg_->agents.end(); i++, index++) {
      if (i->name.empty()) continue;
      agentToAgentsConfIndex[i->name] = index;
      for (auto j = i->protocols.begin(); j != i->protocols.end(); j++) {
        protoToAgentLock_.lock();
        protoToAgent_[*j] = i->name;
        protoToAgentLock_.unlock();
      }
    }
    it = agentToAgentsConfIndex.find(agentName);
    if (it == agentToAgentsConfIndex.end()) return nullptr;
  }
  return &(cfg_->agents[it->second]);
}

int AgentPluginManager::initPlugin(const std::string &agentName, std::shared_ptr<IAgentPlugin> &plugin) {
  //定位采集代理配置
  AgentConf *conf = GetAgentConf(agentName);
  if (conf == nullptr) {
    Error("cannot find AgentConf of {}", agentName);
    return NOT_EXIST_ERROR;
  }

  //根据访问途径不同，选取不同的采集代理插件
  int ret = 0;
  if (conf->path == "local") {
    plugin = std::make_shared<SoAgentPlugin>(plugin_path_, conf);
    //} else if (conf->path == "remote") {
    //	plugin = std::make_shared<RpcAgentPlugin>(plugin_path_, conf);
  } else {
    Error("agent plugin conf path:{} is not supported", conf->path);
    return PARAMS_ERROR;
  }

  //加载采集代理插件
  ret = plugin->Load();
  if (ret != SUCCESS_X) {
    Error("Load plugin pluginPath:{} agentName:{} failed:{}", plugin_path_, agentName, getErrMsg(ret));
    return ret;
  }

  //检查采集代理插件版本号
  // if (plugin->getVersion() != cfg_->agents[it->second].version) {
  //	Warn("plugin({}) version is inconisitent(given {} read {})",
  //			cfg_->agents[it->second].plugin,
  // cfg_->agents[it->second].version, plugin->getVersion());
  //}

  return SUCCESS_X;
}

int AgentPluginManager::DeleteProtoToAgentCache(const std::string &protocolName) {  //查找协议与采集代理名映射，找到则返回
  {
#ifdef LIBGO
    std::lock_guard<co_mutex> lock(protoToAgentLock_);
#else
    std::lock_guard<std::mutex> lock(protoToAgentLock_);
#endif
    auto it = protoToAgent_.find(protocolName);
    if (it != protoToAgent_.end()) {
      protoToAgent_.erase(protocolName);
    }
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
