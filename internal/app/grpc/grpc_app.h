#pragma once

#include <memory>
#include <thread>
#include <atomic>

#include "internal/app/app.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/grpcconf.h"

#include "internal/app/collect/collect_app.h"
#include "internal/app/north/north_app.h"
#include "internal/app/strategy/strategy_app.h"
#include "internal/app/tsdb/tsdb_app.h"

#include "internal/pkg/proto/collect/collect.grpc.pb.h"
#include "internal/pkg/proto/north/north.grpc.pb.h"
#include "internal/pkg/proto/strategy/strategy.grpc.pb.h"
#include "internal/pkg/proto/tsdb/tsdb.grpc.pb.h"

using grpc::Server;
using grpc::ServerContext;
using grpc::Status;
using google::protobuf::Empty;
using internal::pkg::proto::common::ResourceID;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::PostControlReq;
using internal::pkg::proto::common::CommonMsg;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::PushValueReq;
using internal::pkg::proto::collect::Collect;
using internal::pkg::proto::collect::TestResp;
using internal::pkg::proto::collect::ResourceDebugID;
using internal::pkg::proto::collect::GetValueResp;
using internal::pkg::proto::collect::GetValueKEResp;
using internal::pkg::proto::collect::GetDebugResp;
using internal::pkg::proto::collect::GetSpotResp;
using internal::pkg::proto::collect::GetStatusResp;
using internal::pkg::proto::collect::TaskInfo;
using internal::pkg::proto::collect::GetTaskExportReq;
using internal::pkg::proto::collect::GetTaskExportResp;
using internal::pkg::proto::collect::GetTaskCommandResp;
using internal::pkg::proto::collect::PostValueReq;
using internal::pkg::proto::collect::PostValueResp;
using internal::pkg::proto::collect::PostValueKEResp;
using internal::pkg::proto::collect::PostStatusReq;
using internal::pkg::proto::collect::PostDriverSettingReq;
using internal::pkg::proto::collect::PostDriverSettingResp;
using internal::pkg::proto::collect::PostDriverDebugReq;
using internal::pkg::proto::collect::GetDriverDebugResp;
using internal::pkg::proto::collect::PostDevicePrivateReq;
using internal::pkg::proto::north::North;
using internal::pkg::proto::north::XnorthConfigList;
using internal::pkg::proto::north::XnorthConfig;
using internal::pkg::proto::north::XnorthOption;
using internal::pkg::proto::north::PostXnorthStatusReq;
using internal::pkg::proto::north::GetHistoryValueReq;
using internal::pkg::proto::north::GetHistoryValueResp;
using internal::pkg::proto::strategy::Strategy;
using internal::pkg::proto::strategy::GetStrategyListReq;
using internal::pkg::proto::strategy::GetStrategyListResp;
using internal::pkg::proto::strategy::StrategyName;
using internal::pkg::proto::strategy::StrategyNames;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::PostStrategyStatusReq;
using internal::pkg::proto::strategy::PostStrategyRunResp;
using internal::pkg::proto::tsdb::Tsdb;
using internal::pkg::proto::tsdb::GetHistoryDataReq;
using internal::pkg::proto::tsdb::GetHistoryDataResp;
using internal::pkg::proto::tsdb::GetTsdbConfigResp;
using internal::pkg::proto::tsdb::PostTsdbConfigReq;

namespace xbrother {
	namespace xboard {

		class GrpcApp : public IApp, public Collect::Service, public North::Service, public Strategy::Service, public Tsdb::Service {
			public:
				GrpcApp();

				~GrpcApp() override;

				static GrpcApp * GetInstance();

				//获取grpc服务参数
				int Init(IAppContext * context) override;

				//启动grpc服务
				int Start() override;

				//停止grpc服务
				int Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

			public:
				//采集服务接口
				Status GetTest(ServerContext* context, const ResourceID* request, TestResp* response);
				Status GetValue(ServerContext* context, const ResourceID* request, GetValueResp* response);
				Status GetValueKE(ServerContext* context, const ResourceID* request, GetValueKEResp* response);
				Status GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response);
				Status GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response);
				Status GetStatus(ServerContext* context, const ResourceIDs* request, GetStatusResp* response);
				Status DelDevice(ServerContext* context, const ResourceIDs* request, Empty* response);
				Status GetTask(ServerContext* context, const ResourceID* request, CommonMsg* response);
				Status GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response);
				Status PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response);
				Status PostValueKE(ServerContext* context, const PostValueReq* request, PostValueKEResp* response);
				Status PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response);
				Status PostControl(ServerContext* context, const PostControlReq* request, Empty* response);
				Status PostDevice(ServerContext* context, const ResourceIDs* request, Empty* response);
				Status PostTask(ServerContext* context, const TaskInfo* request, Empty* response);
				Status PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response);
				Status PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response);
				Status GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response);
				Status PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response);
				Status GetConfigUI(ServerContext* context, const Empty* request, CommonMsg* response);
				Status PushValue(ServerContext* context, const PushValueReq* request, Empty* response);
				Status PullValue(ServerContext* context, const ResourceIDs* request, PullValueResp* response);

				//北向服务接口
				Status GetXnorthList(ServerContext* context, const Empty* request, XnorthConfigList* response);
				Status PostXnorth(ServerContext* context, const XnorthConfig* request, XnorthConfig* response);
				Status DelXnorth(ServerContext* context, const XnorthOption* request, Empty* response);
				Status PostXnorthStatus(ServerContext* context, const PostXnorthStatusReq* request, Empty* response);
				Status GetSnapValue(ServerContext* context, const ResourceIDs* request, PullValueResp* response);
				Status GetHistoryValue(ServerContext* context, const GetHistoryValueReq* request, GetHistoryValueResp* response);
				Status Control(ServerContext* context, const PostControlReq* request, Empty* response);

				//策略服务接口
				Status GetStrategyList(ServerContext* context, const GetStrategyListReq* request, GetStrategyListResp* response);
				Status GetStrategyContent(ServerContext* context, const StrategyName* request, StrategyContent* response);
				Status PostStrategyContent(ServerContext* context, const StrategyContent* request, Empty* response);
				Status DelStrategy(ServerContext* context, const StrategyNames* request, Empty* response);
				Status PostStrategyStatus(ServerContext* context, const PostStrategyStatusReq* request, Empty* response);
				Status PostStrategyRun(ServerContext* context, const StrategyName* request, PostStrategyRunResp* response);

				//TSDB服务接口
				Status GetHistoryData(ServerContext* context, const GetHistoryDataReq* request, GetHistoryDataResp* response);
				Status GetTsdbConfig(ServerContext* context, const Empty* request, GetTsdbConfigResp* response);
				Status PostTsdbConfig(ServerContext* context, const PostTsdbConfigReq* request, Empty* response);

			private:
				CollectApp * getCollectApp();			//获取采集应用
				NorthApp * getNorthApp();				//获取北向应用
				StrategyApp * getStrategyApp();			//获取策略应用
				TsdbApp * getTsdbApp();					//获取TSDB应用

			private:
				static GrpcApp * g_pGrpcApp;			//grpc服务单例
				AppManager * appmgr;					//服务总管
				std::atomic<bool> isStarted;			//grpc启动标志
				std::shared_ptr<GrpcConf> cfg_;			//gprc配置
				std::unique_ptr<Server> grpc_server_;	//grpc服务实例
				std::thread grpc_main_thread_;			//grpc服务主线程
		};

#ifdef __cplusplus
		extern "C" {
#endif
			IApp * CreateApp();
#ifdef __cplusplus
		}
#endif

	} // namespace xboard
} // namespace xbrother

