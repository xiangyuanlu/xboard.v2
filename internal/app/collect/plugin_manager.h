#pragma once

#include <string>
#include <unordered_map>
#include <memory>
#include <vector>

#include "lib/types/agent.h"

namespace xbrother {
namespace xboard {

typedef IAgent *(*AGENT_CREATE_FUNC)();

typedef std::string (*AGENT_VER_FUNC)();

class AgentPlugin {
  public:
    AgentPlugin(const std::string &so_path);

    ~AgentPlugin();

    bool Load();

    bool UnLoad();

    bool CreateAgent(std::shared_ptr<IAgent> &agent);

  private:
    void *handle_;
    AGENT_CREATE_FUNC func_handle_;
    std::string name_;
    std::string version_;
  public:
    const std::string &getVersion() const;

  private:
    std::string path_;
};

class PluginManager {
  public:
    PluginManager();

    ~PluginManager();

    bool Init(const std::string &filePath, const std::string &protocolPath, const std::string &pluginPath,
              const std::string &agentPath);

    bool CreateAgent(const std::string &protocol, std::shared_ptr<IAgent> &agent, std::string &agentTemplate);

    bool getAgentName(const std::string &protocolName, std::string &agentName);

  private:
    std::string protocol_path_;
    std::string plugin_path_;
    std::string agents_path_;
    std::unordered_map<std::string, std::string> pa_;
    std::unordered_map<std::string, std::shared_ptr<AgentPlugin>> plugins_;

    void initPA(const std::string &filePath);

    bool initPlugin(const std::string &plugin_name);
};
} // namespace xboard
} // namespace xbrother
