#include <dlfcn.h>

#include "process_plugin_so.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		SoProcessPlugin::SoProcessPlugin() {
		}

		SoProcessPlugin::~SoProcessPlugin() {
			UnLoad();
		}

		SoProcessPlugin::SoProcessPlugin(const std::string &plugin_path, ProcessorConf *cfg):
			plugin_path_(plugin_path), cfg_(cfg), handle_(nullptr) {

			}

		int SoProcessPlugin::Load() {
			//已加载过
			so_file_ = plugin_path_ + "/" + cfg_->plugin;
			if (handle_) {
				Info("Load plugin {} already", so_file_);
				return SUCCESS_X;
			}

			//打开so
			handle_ = dlopen(so_file_.c_str(), RTLD_LAZY);
			if (!handle_) {
				Error("Load dlopen {} failed:{}", so_file_, dlerror());
				return DL_OPEN_ERROR;
			}

			Info("Load plugin {} success", so_file_);
			return SUCCESS_X;
		}

		int SoProcessPlugin::UnLoad() {
			//没加载过
			if (!handle_) {
				return SUCCESS_X;
			}

			//关闭so
			if (dlclose(handle_) != 0) {
				Error("UnLoad dlclose {} failed:{}", so_file_, dlerror());
				return DL_CLOSE_ERROR;
			}

			handle_ = nullptr;
			return SUCCESS_X;
		}

		int SoProcessPlugin::CreateProcessor(std::shared_ptr<Processor> &processor) {
			//没加载成功
			if (!handle_) {
				Error("handle is null");
				return DL_HANDLE_NULL;
			}

			//构造处理器
			processor = std::make_shared<Processor>();
			for (auto func : ProcessFuncs) {
				auto func_handle = dlsym(handle_, func.c_str());
				if (!func_handle) {
					Error("dlsym {} failed:{}", func, dlerror());
					return DL_SYM_ERROR;
				}

				processor->SetFunc(func, func_handle);
			}

			return SUCCESS_X;
		}

		const std::string SoProcessPlugin::GetVersion() {
			return "0.0.1";
		}

	} // namespace xboard
} // namespace xbrother
