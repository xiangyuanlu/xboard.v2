#pragma once

#include <memory>
#include <string>

#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"
#include "internal/pkg/config/collectconf.h"

#include "internal/app/grpc/board.grpc.pb.h"

using grpc::Server;
using grpc::ServerContext;
using grpc::Status;
using google::protobuf::Empty;
using board::Board;
using board::ResourceID;
using board::TestResp;
using board::ResourceDebugID;
using board::GetValueResp;
using board::GetDebugResp;
using board::GetSpotResp;
using board::GetStatusResp;
using board::TaskInfo;
using board::GetTaskExportReq;
using board::GetTaskExportResp;
using board::GetTaskCommandResp;
using board::PostValueReq;
using board::PostValueResp;
using board::PostStatusReq;
using board::PostControlReq;
using board::PostDeviceReq;
using board::PostDriverSettingReq;
using board::PostDriverSettingResp;
using board::PostDriverDebugReq;
using board::GetDriverDebugResp;
using board::PostDevicePrivateReq;
using board::CommonMsg;

namespace xbrother {
	namespace xboard {

		class CollectApp : public IApp {
			public:
				CollectApp();

				~CollectApp() override;

				bool Init(IAppContext * cfg) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

			public:
				Status GetTest(const ResourceID* request, TestResp* response);
				Status GetValue(const ResourceDebugID* request, GetValueResp* response);
				Status GetValueKE(const ResourceDebugID* request, GetValueResp* response);
				Status GetDebug(const ResourceDebugID* request, GetDebugResp* response);
				Status GetSpot(const ResourceID* request, GetSpotResp* response);
				Status GetStatus(const ResourceID* request, GetStatusResp* response);
				Status DelDevice(const ResourceID* request, Empty* response);
				Status GetTask(const ResourceID* request, TaskInfo* response);
				Status GetTaskExport(const GetTaskExportReq* request, GetTaskExportResp* response);
				Status GetTaskCommand(const ResourceID* request, GetTaskCommandResp* response);
				Status PostValue(const PostValueReq* request, PostValueResp* response);
				Status PostValueKE(const PostValueReq* request, PostValueResp* response);
				Status PostStatus(const PostStatusReq* request, Empty* response);
				Status PostControl(const PostControlReq* request, Empty* response);
				Status PostDevice(const PostDeviceReq* request, Empty* response);
				Status PostTask(const TaskInfo* request, Empty* response);
				Status PostDriverSetting(const PostDriverSettingReq* request, PostDriverSettingResp* response);
				Status PostDriverDebug(const PostDriverDebugReq* request, Empty* response);
				Status GetDriverDebug(const ResourceDebugID* request, GetDriverDebugResp* response);
				Status PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response);


				//int getTest(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getValue(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postValue(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getValueKE(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postValueKE(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getSpot(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getStatus(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postStatus(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postControl(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postDevice(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int deleteDevice(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getTask(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getTaskExport(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postTask(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getTaskCommand(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postDriverSetting(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postDriverDebug(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int getDriverDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json, std::string &err_msg);

				//int postDevicePrivate(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg);

			private:
				std::shared_ptr<CollectConf> cfg_;

				//int max_debug_count_;
				//int count_;
				//std::shared_ptr<IAppContext> context_;
				//std::mutex lock_;
				//AgentManager agent_mgr_;

				//inline void set_error(int ret, std::string &err_msg);

				//string getDebugLogDir();
		};
	} //namespace xboard
} //namespace xbrother

