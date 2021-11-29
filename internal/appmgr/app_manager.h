//
// Created by zhangyongchang on 2020/3/3.
//

#ifndef XBOARD_APP_MANAGER_H
#define XBOARD_APP_MANAGER_H

#include "internal/appcontext.h"
#include "internal/pkg/config/config.h"

#include "internal/pkg/linker/interface_transfer.h"
#include "internal/pkg/linker/metric_data_transfer.h"

#include "internal/app/api/http_api_app.h"
#include "internal/app/collect/collect_app.h"
#include "internal/app/strategy/strategy_app.h"

#ifndef TSDB
#include "internal/app/tsdb/xtsdb_app.h"
#endif

namespace xbrother {
	namespace xboard {
		class AppManager : public IAppContext {
			public:
				AppManager();

				~AppManager() override;

				bool Init(const std::shared_ptr<xbrother::util::Config> &cfg, const std::shared_ptr<IAppContext> &context);

				bool Start();

				bool Stop();

				bool GetConfig(const std::string &app_name, std::unordered_map<std::string, std::string> &params) override;

				int RegisterApi(const std::string &api_uri, const ApiJsonCallBack &cb) override;

				int RegisterApi(const std::string &api_uri, const ApiMapCallBack &cb) override;

				int UnregisterApi(const std::string &api_uri) override;

				int RegisterDataSubscriber(const std::string &app_name, std::shared_ptr<publisher::IPublisher> pub) override;

				int UnregisterDataSubscriber(const std::string &app_name) override;

				int CallApi(const std::string &api_uri, const Poco::JSON::Object &req_data, Poco::JSON::Object &res_data,
						std::string &err_msg) override;

				int CallApi(const std::string &api_uri, const std::map<std::string, std::string> &req_data,
						Poco::JSON::Object &res_data, std::string &err_msg) override;

			private:
				std::shared_ptr<xbrother::util::Config> cfg_;
				std::shared_ptr<MetricDataTransfer> data_transfer_;
				InterfaceTransfer api_transfer_;
				HttpApiApp api_app_;
				CollectApp collect_app_;
				xbrother::strategy::StrategyApp strategy_app_;
#ifndef TSDB
				xbrother::xtsd::XtsdApp xtsd_app_;
#endif
		};
	} //xboard
} //xbrother

#endif //XBOARD_APP_MANAGER_H
