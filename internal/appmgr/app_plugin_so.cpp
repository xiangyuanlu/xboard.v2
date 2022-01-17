#include <dlfcn.h>

#include "internal/appmgr/app_plugin_so.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		SoAppPlugin::SoAppPlugin() : cfg_(nullptr), handle_(nullptr) {
		}

		SoAppPlugin::~SoAppPlugin() {
			UnLoad();
		}

		SoAppPlugin::SoAppPlugin(const std::string &plugin_path, AppConf *cfg) : plugin_path_(plugin_path), cfg_(cfg), handle_(nullptr) {
		}

		int SoAppPlugin::Load() {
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

		int SoAppPlugin::UnLoad() {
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

		int SoAppPlugin::CreateApp(std::shared_ptr<IApp> &app) {
			//没加载成功
			if (!handle_) {
				Error("handle is null");
				return DL_HANDLE_NULL;
			}

			//定位CreateApp
			auto func_handle = (CREATEAPP_FUNC)dlsym(handle_, "CreateApp");
			if (!func_handle) {
				Error("dlsym CreateApp failed:{}", dlerror());
				return DL_SYM_ERROR;
			}

			//构造APP
			IApp * pApp = func_handle();
			if (!pApp) {
				Error("call CreateApp failed");
				return UNKNOW_ERROR;
			}

			app.reset(pApp);
			return SUCCESS_X;
		}

		const std::string SoAppPlugin::GetVersion() {
			return "0.0.1";
		}

	} // namespace xboard
} // namespace xbrother
