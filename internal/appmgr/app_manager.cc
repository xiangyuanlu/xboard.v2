//
// Created by zhangyongchang on 2020/3/3.
//

#include "app_manager.h"

#include "publisher/push_helper.h"

#include "lib/log/log.h"

namespace xbrother {
	namespace xboard {

		AppManager::AppManager():
			cfg_(nullptr),
			data_transfer_(std::make_shared<MetricDataTransfer>()){

			}

		AppManager::~AppManager() {

		}

		bool AppManager::Init(const std::shared_ptr<xbrother::util::Config> &cfg, const std::shared_ptr<IAppContext> &context) {
			cfg_ = cfg;
			if (!collect_app_.Init(context)) {
				Errorf("collect init failed");
				return false;
			}

			if (!strategy_app_.Init(context)) {
				Errorf("strategy init failed");
				return false;
			}
			if (!api_app_.Init(context)) {
				Errorf("api init failed");
				return false;
			}

#ifndef TSDB
			if (!xtsd_app_.Init(context)) {
				Errorf("xtsd init failed");
			}
#endif
			xbrother::pub::pushHelper::getPushlish().setCallBack(data_transfer_);
			return true;
		}

		bool AppManager::Start() {
			if (!collect_app_.Start()) {
				Errorf("collect start failed");
				return false;
			}
			if (!strategy_app_.Start()) {
				Errorf("strategy start failed");
				return false;
			}
			api_app_.Start();
			return true;
		}

		bool AppManager::Stop() {
			api_app_.Stop();
			collect_app_.Stop();
			strategy_app_.Stop();
#ifndef TSDB
			xtsd_app_.Stop();
#endif
			return true;
		}

		bool AppManager::GetConfig(const std::string &app_name, std::unordered_map<std::string, std::string> &params) {
			cfg_->GetModule(app_name, params);
			return true;
		}

		int AppManager::RegisterApi(const std::string &api_uri, const ApiJsonCallBack &cb) {
			return api_transfer_.RegisterApi(api_uri, cb);
		}

		int AppManager::RegisterApi(const std::string &api_uri, const ApiMapCallBack &cb) {
			return api_transfer_.RegisterApi(api_uri, cb);
		}

		int AppManager::UnregisterApi(const std::string &api_uri) {
			return api_transfer_.UnregisterApi(api_uri);
		}

		int AppManager::RegisterDataSubscriber(const std::string &app_name, std::shared_ptr<publisher::IPublisher> pub) {
			return data_transfer_->RegistryDataSubscriber(app_name, pub);
		}

		int AppManager::UnregisterDataSubscriber(const std::string &app_name) {
			return data_transfer_->UnregisterDataSubscriber(app_name);
		}

		int AppManager::CallApi(const std::string &api_uri, const Poco::JSON::Object &req_data, Poco::JSON::Object &res_data,
				std::string &err_msg) {
			return api_transfer_.CallApi(api_uri, req_data, res_data, err_msg);
		}

		int AppManager::CallApi(const std::string &api_uri, const std::map<std::string, std::string> &req_data,
				Poco::JSON::Object &res_data, std::string &err_msg) {
			return api_transfer_.CallApi(api_uri, req_data, res_data, err_msg);
		}
	} //xboard
} //xbrother
