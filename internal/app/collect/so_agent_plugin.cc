#include <dlfcn.h>

#include "so_agent_plugin.h"

namespace xbrother {
	namespace xboard {

		SoAgentPlugin::SoAgentPlugin(const std::string &plugin_path, AgentConf *cfg):
			plugin_path_(plugin_path), cfg_(cfg), handle_(nullptr), func_handle_(nullptr) {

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

			//获取创建采集代理接口
			func_handle_ = (AGENT_CREATE_FUNC) dlsym(handle_, "CreateAgent");
			if (!func_handle_) {
				Error("Load dlsym {} find func(CreateAgent) failed:{}", so_file_, dlerror());
				return false;
			}

			//获取so版本
			auto ver_func = (AGENT_VER_FUNC) dlsym(handle_, "GetVer");
			if (!ver_func) {
				Error("Load dlsym {} find func(GetVer) failed:{}", so_file_, dlerror());
				return false;
			}
			version_ = ver_func();

			Info("Load plugin {} ver:{} success", so_file_, version_);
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
			func_handle_ = nullptr;
			return true;
		}

		bool SoAgentPlugin::CreateAgent(std::shared_ptr<IAgent> &agent) {
			//没加载或没有采集代理创建函数
			if (!handle_ || !func_handle_) {
				Error("CreateAgent handle or func_handle is null");
				return false;
			}

			//创建采集代理
			IAgent *ins = func_handle_();
			if (!ins) {
				Error("CreateAgent func_handle return null");
				return false;
			}

			agent.reset(ins);
			return true;
		}

		const std::string &SoAgentPlugin::GetVersion() const {
			return version_;
		}

	} // namespace xboard
} // namespace xbrother
