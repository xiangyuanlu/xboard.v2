#pragma once

#include <memory>
#include <string>

#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"
#include "internal/pkg/config/collectconf.h"
#include "internal/app/grpc/board.grpc.pb.h"
#include "internal/app/collect/drivers/agent.h"

#include "third_party/libgo/libgo/coroutine.h"

#include "agent_plugin_manager.h"

#include "pkg/cmdbapi/resource.h"

using grpc::Server;
using grpc::ServerContext;
using grpc::Status;
using google::protobuf::Empty;
using board::Board;
using board::ResourceID;
using board::ResourceIDs;
using board::TestResp;
using board::ResourceDebugID;
using board::GetValueResp;
using board::GetValueKEResp;
using board::GetDebugResp;
using board::GetSpotResp;
using board::GetStatusResp;
using board::TaskInfo;
using board::GetTaskExportReq;
using board::GetTaskExportResp;
using board::GetTaskCommandResp;
using board::PostValueReq;
using board::PostValueResp;
using board::PostValueKEResp;
using board::PostStatusReq;
using board::PostControlReq;
using board::PostDriverSettingReq;
using board::PostDriverSettingResp;
using board::PostDriverDebugReq;
using board::GetDriverDebugResp;
using board::PostDevicePrivateReq;
using board::CommonMsg;
using board::PushValueReq;

namespace xbrother {
	namespace xboard {

		class CollectApp : public IApp, public IPlatform {
			public:
				CollectApp();

				~CollectApp() override;

				bool Init(IAppContext * cfg) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				bool PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) override;

				bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) override;

			public:
				int GetTest(const ResourceID* request, TestResp* response);
				int GetValue(const ResourceID* request, GetValueResp* response);
				int GetValueKE(const ResourceID* request, GetValueKEResp* response);
				int GetDebug(const ResourceDebugID* request, GetDebugResp* response);
				int GetSpot(const ResourceID* request, GetSpotResp* response);
				int GetStatus(const ResourceIDs* request, GetStatusResp* response);
				int DelDevice(const ResourceIDs* request, Empty* response);
				int GetTask(const ResourceID* request, CommonMsg* response);
				int GetTaskExport(const GetTaskExportReq* request, GetTaskExportResp* response);
				int GetTaskCommand(const ResourceID* request, GetTaskCommandResp* response);
				int PostValue(const PostValueReq* request, PostValueResp* response);
				int PostValueKE(const PostValueReq* request, PostValueKEResp* response);
				int PostStatus(const PostStatusReq* request, Empty* response);
				int PostControl(const PostControlReq* request, Empty* response);
				int PostDevice(const ResourceIDs* request, Empty* response);
				int PostTask(const TaskInfo* request, Empty* response);
				int PostDriverSetting(const PostDriverSettingReq* request, PostDriverSettingResp* response);
				int PostDriverDebug(const PostDriverDebugReq* request, Empty* response);
				int GetDriverDebug(const ResourceDebugID* request, GetDriverDebugResp* response);
				int PostDevicePrivate(const PostDevicePrivateReq* request, CommonMsg* response);
				int GetConfigUI(const Empty* request, CommonMsg* response);
				int PushValue(const PushValueReq* request, Empty* response);
				int PullValue(const ResourceIDs* request, PullValueResp* response);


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
				//添加设备的具体实现
				bool addBoard(const std::shared_ptr<resource::IBoardItem> &board);

				//更新设备的具体实现
				int updateBoard(const std::string &resID, std::shared_ptr<Agent> agent = nullptr);

				//根据测点ID定位采集代理
				std::shared_ptr<Agent> findAgentByResourceID(const std::string &resourceID);

				//根据Agent定位采集代理名
				std::string findNameByAgent(const std::shared_ptr<Agent> &agent);

				//按Agent对测点ID分组
				int groupResourceIDsByAgent(const ResourceIDs *ids, std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>> &agentToResIDs);

			private:
				bool isStarted;															//服务启动标志
				std::shared_ptr<CollectConf> cfg_;										//服务配置
				bool isV3_;																//KE版本号
				AgentPluginManager * pluginMgr_;										//采集插件管理器
				std::unordered_map<std::string, std::shared_ptr<Agent>> nameToAgent_;	//代理名与代理映射
				std::unordered_map<std::shared_ptr<Agent>, std::string> agentToName_;	//代理与代理名映射
				std::unordered_map<std::string, std::shared_ptr<Agent>> resToAgent_;	//测点与代理映射
				co_mutex nameToAgentLock_, resToAgentLock_;								//两个映射互斥锁
				std::thread collect_main_thread_;										//采集服务主线程
				std::shared_ptr<co_chan<std::string>> updateFailQueue_;					//设备更新失败队列
				std::shared_ptr<IBroker> processor_;									//下游的处理器
		};

	} //namespace xboard
} //namespace xbrother

