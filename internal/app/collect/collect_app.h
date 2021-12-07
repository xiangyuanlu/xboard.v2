#ifndef XBOARD_COLLECT_APP_H
#define XBOARD_COLLECT_APP_H

#include <memory>
#include <mutex>
#include <deque>

#include "internal/app/app.h"
#include "agent_manager.h"

namespace xbrother {
	namespace xboard {

		class CollectApp : public IApp {
			public:
				CollectApp();

				~CollectApp() override;

				bool Init(const std::shared_ptr<AppConf> &cfg) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				int getTest(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getValue(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postValue(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getValueKE(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postValueKE(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getSpot(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getStatus(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postStatus(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postControl(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postDevice(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int deleteDevice(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getTask(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getTaskExport(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postTask(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getTaskCommand(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postDriverSetting(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postDriverDebug(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				int getDriverDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				int postDevicePrivate(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);
			private:
				bool isV3_;
				int max_debug_count_;
				int count_;
				std::shared_ptr<IAppContext> context_;
				std::mutex lock_;
				AgentManager agent_mgr_;

				bool checkAuth(const std::unordered_map<std::string, std::string> &params);

				inline void set_error(int ret, std::string &err_msg);

				void registry_api();

				string getDebugLogDir();
		};
	} //namespace xboard
} //namespace xbrother

#endif //XBOARD_COLLECT_APP_H
