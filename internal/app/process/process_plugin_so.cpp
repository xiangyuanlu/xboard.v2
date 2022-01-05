#include <dlfcn.h>

#include "so_process_plugin.h"

namespace xbrother {
	namespace xboard {

		SoProcessPlugin::SoProcessPlugin(const std::string &plugin_path, ProcessorConf *cfg):
			plugin_path_(plugin_path), cfg_(cfg), handle_(nullptr) {

			}

		SoProcessPlugin::~SoProcessPlugin() {
			UnLoad();
		}

		bool SoProcessPlugin::Load() {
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

		bool SoProcessPlugin::UnLoad() {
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

		bool SoProcessPlugin::CreateProcessor(std::shared_ptr<Processor> &processor) {
			//没加载成功
			if (!handle_) {
				Error("CreateProcessor handle is null");
				return false;
			}

			//构造处理器
			processor = std::make_shared<Processor>();
			for (auto func : ProcessFuncs) {
				auto func_handle = dlsym(handle_, func);
				if (!func_handle) {
					Error("CreateProcessor dlsym {} failed:{}", func, dlerror());
					return false;
				}

				processor->SetFunc(func, func_handle);
			}

			return true;
		}

		const std::string &SoProcessPlugin::GetVersion() const {
			return "0.0.1";
		}

	} // namespace xboard
} // namespace xbrother
