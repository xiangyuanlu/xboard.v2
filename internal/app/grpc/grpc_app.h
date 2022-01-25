#pragma once

#include <memory>
#include <thread>
#include <atomic>

#include "internal/app/app.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/grpcconf.h"
#include "internal/app/collect/collect_app.h"

#include "internal/pkg/proto/collect/collect.grpc.pb.h"
#include "internal/pkg/proto/north/north.grpc.pb.h"

using grpc::Server;
using grpc::ServerContext;
using grpc::Status;
using google::protobuf::Empty;
using collect::Collect;
using common::ResourceID;
using common::ResourceIDs;
using collect::TestResp;
using collect::ResourceDebugID;
using collect::GetValueResp;
using collect::GetValueKEResp;
using collect::GetDebugResp;
using collect::GetSpotResp;
using collect::GetStatusResp;
using collect::TaskInfo;
using collect::GetTaskExportReq;
using collect::GetTaskExportResp;
using collect::GetTaskCommandResp;
using collect::PostValueReq;
using collect::PostValueResp;
using collect::PostValueKEResp;
using collect::PostStatusReq;
using common::PostControlReq;
using collect::PostDriverSettingReq;
using collect::PostDriverSettingResp;
using collect::PostDriverDebugReq;
using collect::GetDriverDebugResp;
using collect::PostDevicePrivateReq;
using common::CommonMsg;
using collect::PushValueReq;
using common::PullValueResp;
using north::North;
using north::XnorthConfigList;
using north::XnorthConfig;

namespace xbrother {
	namespace xboard {

		class GrpcApp : public IApp, public Collect::Service, public North::Service {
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

			private:
				CollectApp * getCollectApp();			//获取采集应用
				NorthApp * getNorthApp();				//获取北向应用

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

