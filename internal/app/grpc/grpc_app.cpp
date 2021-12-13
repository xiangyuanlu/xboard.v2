#include "grpc_app.h"

#include "internal/appmgr/app_manager.h"

#include "pkg/util/log/log.h"

#include "grpcpp/server_builder.h"

using grpc::ServerBuilder;

namespace xbrother {
	namespace xboard {

		static AppManager * appmgr; //服务总管

		GrpcApp::GrpcApp() : isStarted(false) {}

		GrpcApp::~GrpcApp() {
			Stop();
		}

		bool GrpcApp::Init(IAppContext * context) {
			if (context == nullptr) {
				return false;
			}

			//解析grpc服务配置文件
			cfg_ = std::make_shared<GrpcConf>();
			appmgr = dynamic_cast<AppManager*>(context);
			xpack::json::decode_file(appmgr->GetXboardConf()->grpc.conf, *cfg_);

			return true;
		}

		bool GrpcApp::Start() {
			if (!isStarted) {
				//grpc网络服务地址
				char buf[64] = {0};
				snprintf(buf, sizeof(buf), "%s:%d", cfg_->ip.c_str(), cfg_->port);

				//启动grpc服务，以独立的线程运行
				ServerBuilder builder;
				builder.AddListeningPort(std::string(buf), grpc::InsecureServerCredentials());
				builder.RegisterService(this);
				grpc_server_ = builder.BuildAndStart();
				Info("GrpcApp listening on {}", buf);
				std::thread tm([&]{ grpc_server_->Wait(); });
				grpc_main_thread_.swap(tm);
				isStarted = true;
			}

			return true;
		}

		bool GrpcApp::Stop() {
			//grpc优雅退出
			if (isStarted) {
				grpc_server_->Shutdown();
				grpc_main_thread_.join();
				Infof("GrpcApp stopped");
				isStarted = false;
			}
			return true;
		}

		std::string GrpcApp::GetName() {
			return "grpc";
		}

		std::string GrpcApp::GetVersion() {
			return "0.0.1";
		}

		Status GrpcApp::GetTest(ServerContext* context, const ResourceID* request, TestResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetTest(request, response);
		}

		Status GrpcApp::GetValue(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetValue(request, response);
		}

		Status GrpcApp::GetValueKE(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetValueKE(request, response);
		}

		Status GrpcApp::GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetDebug(request, response);
		}

		Status GrpcApp::GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetSpot(request, response);
		}

		Status GrpcApp::GetStatus(ServerContext* context, const ResourceID* request, GetStatusResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetStatus(request, response);
		}

		Status GrpcApp::DelDevice(ServerContext* context, const ResourceID* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->DelDevice(request, response);
		}

		Status GrpcApp::GetTask(ServerContext* context, const ResourceID* request, TaskInfo* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetTask(request, response);
		}

		Status GrpcApp::GetTaskExport(ServerContext* context, const GetTaskExportReq* request, GetTaskExportResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetTaskExport(request, response);
		}

		Status GrpcApp::GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetTaskCommand(request, response);
		}

		Status GrpcApp::PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostValue(request, response);
		}

		Status GrpcApp::PostValueKE(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostValueKE(request, response);
		}

		Status GrpcApp::PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostStatus(request, response);
		}

		Status GrpcApp::PostControl(ServerContext* context, const PostControlReq* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostControl(request, response);
		}

		Status GrpcApp::PostDevice(ServerContext* context, const PostDeviceReq* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostDevice(request, response);
		}

		Status GrpcApp::PostTask(ServerContext* context, const TaskInfo* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostTask(request, response);
		}

		Status GrpcApp::PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostDriverSetting(request, response);
		}

		Status GrpcApp::PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostDriverDebug(request, response);
		}

		Status GrpcApp::GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->GetDriverDebug(request, response);
		}

		Status GrpcApp::PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response) {
			//避免不必要的序列化和反序列化，不将context调用抽象成CallGrpc
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口
			return appmgr->GetCollectApp()->PostDevicePrivate(request, response);
		}

	} //xboard
} //xbrother
