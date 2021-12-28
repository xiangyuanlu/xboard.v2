#include <dlfcn.h>

#include "so_agent_plugin.h"

namespace xbrother {
	namespace xboard {

		SoAgentPlugin::SoAgentPlugin(const std::string &plugin_path, AgentConf *cfg):
			plugin_path_(plugin_path), cfg_(cfg), handle_(nullptr) {

			}

		SoAgentPlugin::~SoAgentPlugin() {
			UnLoad();
		}

		bool SoAgentPlugin::Load() {
			//已加载过
			so_file_ = plugin_path_ + "/" + cfg_->plugin;
			if (handle_) {
				Info("Load plugin {} already", so_file_);
				return true;
			}

			//打开so
			handle_ = dlopen(so_file_.c_str(), RTLD_LAZY);
			if (!handle_) {
				Error("Load dlopen {} failed:{}", so_file_, dlerror());
				return false;
			}

			Info("Load plugin {} success", so_file_);
			return true;
		}

		bool SoAgentPlugin::UnLoad() {
			//没加载过
			if (!handle_) {
				return true;
			}

			//关闭so
			if (dlclose(handle_) != 0) {
				Error("UnLoad dlclose {} failed:{}", so_file_, dlerror());
				return false;
			}

			handle_ = nullptr;
			return true;
		}

		bool SoAgentPlugin::CreateAgent(std::shared_ptr<Agent> &agent) {
			//没加载成功
			if (!handle_) {
				Error("CreateAgent handle is null");
				return false;
			}

			//构造采集代理
			agent = std::make_shared<Agent>();
			for (auto func : AgentFuncs) {
				auto func_handle = (INITDRV_FUNC)dlsym(handle_, func);
				if (!func_handle) {
					Error("CreateAgent dlsym {} failed:{}", func, dlerror());
					return false;
				}

				agent->SetFunc(func, func_handle);
			}

			return true;
		}

		const std::string &SoAgentPlugin::GetVersion() const {
			return "0.0.1";
		}

	} // namespace xboard
} // namespace xbrother
