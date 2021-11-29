#include "plugin_manager.h"

#include <exception>
#include <dlfcn.h>

#include "Poco/JSON/Parser.h"
#include "Poco/FileStream.h"

#include "lib/log/log.h"

namespace xbrother {
	namespace xboard {
		PluginManager::PluginManager() {

		}

		PluginManager::~PluginManager() {

		}

		bool PluginManager::Init(const std::string &filePath, const std::string &protocolPath,
				const std::string &pluginPath, const std::string &agentPath) {
			protocol_path_ = protocolPath;
			plugin_path_ = pluginPath;
			agents_path_ = agentPath;
			initPA(filePath);
			return initPlugin("ModbusAgent");
		}

		bool
			PluginManager::CreateAgent(const std::string &protocol, std::shared_ptr<IAgent> &agent, std::string &agentTemplate) {
				if (pa_.find(protocol) == pa_.end()) {
					if (!getAgentName(protocol, agentTemplate)) {
						Errorf("%s create agent failed", protocol.c_str());
						return false;
					}
				} else {
					agentTemplate = pa_.find(protocol)->second;
				}
				if (plugins_.find(agentTemplate) == plugins_.end()) {
					initPlugin(agentTemplate);
				}
				if (plugins_.find(agentTemplate) == plugins_.end() || plugins_[agentTemplate] == nullptr) {
					Errorf("%s create agent failed: not support(%s)", protocol.c_str(), agentTemplate.c_str());
					return false;
				}
				return plugins_[agentTemplate]->CreateAgent(agent);
			}

		bool PluginManager::getAgentName(const std::string &protocolName, std::string &agentName) {
			Poco::JSON::Parser parser;
			std::string filePath = protocol_path_;
			filePath += "/" + protocolName + ".json";
			try {
				Poco::FileInputStream f(filePath);
				parser.parse(f);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
					return false;
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					return false;
				}
				if (obj->get("agent").isEmpty()) {
					return false;
				}
				agentName = obj->get("agent").toString();
			} catch (const std::exception &e) {
				Errorf("PluginManager read protocol file(%s) failed : %s", protocolName.c_str(), e.what());
				return false;
			}

			return true;
		}

		void PluginManager::initPA(const std::string &filePath) {
			Poco::JSON::Parser parser;
			try {
				Poco::FileInputStream f(filePath);
				Infof("plugin file path:%s", filePath.c_str());
				parser.parse(f);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
					return;
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					return;
				}
				Poco::JSON::Array::Ptr agents = obj->getArray("agents");
				for (auto i = agents->begin(); i != agents->end(); i++) {
					auto item = i->extract<Poco::JSON::Object::Ptr>();
					if (item->get("name").isEmpty()) {
						continue;
					}
					auto protocols = item->getArray("protocols");
					std::string agentName = item->get("name").convert<std::string>();
					for (auto j = protocols->begin(); j != protocols->end(); j++) {
						this->pa_[j->convert<std::string>()] = agentName;
					}
				}
			} catch (const std::exception &e) {
				Errorf("PluginManager init faield : %s", e.what());
			}
		}

		bool PluginManager::initPlugin(const std::string &plugin_name) {
			Poco::JSON::Parser parser;
			std::string name;
			std::string ver;
			std::string so_path;
			try {
				Poco::FileInputStream f(agents_path_);
				Infof("plugin file path:%s", agents_path_.c_str());
				parser.parse(f);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
					return false;
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					return false;
				}
				Poco::JSON::Array::Ptr agents = obj->getArray("agents");
				for (auto i = agents->begin(); i != agents->end(); i++) {
					auto item = i->extract<Poco::JSON::Object::Ptr>();
					if (item->get("name").isEmpty()) {
						continue;
					}
					name = item->get("name").toString();
					if (plugin_name.find(name) == std::string::npos) {
						continue;
					}
					ver = item->get("version").toString();
					so_path = plugin_path_;
					so_path.append("/");
					so_path.append(item->get("plugin").toString());

					auto plugin_info = std::make_shared<AgentPlugin>(so_path);
					if (!plugin_info->Load()) {
						return false;
					}
					if (plugin_info->getVersion() != ver) {
						Warnf("plugin(%s) version is inconisitent(given %s  read %s)", item->get("plugin").toString().c_str(),
								ver.c_str(), plugin_info->getVersion().c_str());
					}
					plugins_[name] = plugin_info;
					return true;
				}
			} catch (const std::exception &e) {
				Errorf("PluginManager initPlugin failed : %s", e.what());
			}

			return false;
		}

		AgentPlugin::AgentPlugin(const std::string &so_path) :
			path_(so_path),
			handle_(nullptr),
			func_handle_(nullptr) {

			}

		AgentPlugin::~AgentPlugin() {
			UnLoad();
		}

		bool AgentPlugin::Load() {
			if (handle_) {
				return true;
			}
			handle_ = dlopen(path_.c_str(), RTLD_LAZY);
			if (!handle_) {
				Errorf("Load plugin(%s) failed: %s", path_.c_str(), dlerror());
				return false;
			}
			func_handle_ = (AGENT_CREATE_FUNC) dlsym(handle_, "CreateAgent");
			if (!func_handle_) {
				Errorf("Load plugin(%s) find func(CreateAgent) failed: %s", path_.c_str(), dlerror());
				return false;
			}

			auto ver_func = (AGENT_VER_FUNC) dlsym(handle_, "GetVer");
			if (!ver_func) {
				Errorf("Load plugin(%s) find func(GetVer) failed: %s", path_.c_str(), dlerror());
				return false;
			}
			version_ = ver_func();
			Warnf("Load plugin(%s) success(%s)", path_.c_str(), version_.c_str());
			return true;
		}

		bool AgentPlugin::UnLoad() {
			if (!handle_) {
				return true;
			}
			dlclose(handle_);
			handle_ = nullptr;
			func_handle_ = nullptr;
			return true;
		}

		bool AgentPlugin::CreateAgent(std::shared_ptr<IAgent> &agent) {
			if (!handle_ || !func_handle_) {
				return false;
			}
			IAgent *ins = func_handle_();
			if (!ins)
				return false;

			agent.reset(ins);

			return true;
		}

		const std::string &AgentPlugin::getVersion() const {
			return version_;
		}
	} // namespace xboard
} // namespace xbrother
