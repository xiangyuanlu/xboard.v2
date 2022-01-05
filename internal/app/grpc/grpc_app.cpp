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
				Error("context is null");
				return false;
			}

			//解析grpc服务配置文件
			cfg_ = std::make_shared<GrpcConf>();
			appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast failed");
				return false;
			}
			xpack::json::decode_file(appmgr->GetXboardConf()->grpc.conf, *cfg_);

			if (cfg_->ip.empty() || cfg_->port < 0) {
				Error("grpc app ip:{} port:{} params err", cfg_->ip, cfg_->port);
				return false;
			}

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
			//改为通过AppManger获取相应的APP业务，并直接调用对应接口（下同）
			appmgr->GetCollectApp()->GetTest(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetValue(ServerContext* context, const ResourceID* request, GetValueResp* response) {
			appmgr->GetCollectApp()->GetValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetValueKE(ServerContext* context, const ResourceID* request, GetValueKEResp* response) {
			appmgr->GetCollectApp()->GetValueKE(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response) {
			appmgr->GetCollectApp()->GetDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response) {
			appmgr->GetCollectApp()->GetSpot(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetStatus(ServerContext* context, const ResourceIDs* request, GetStatusResp* response) {
			appmgr->GetCollectApp()->GetStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::DelDevice(ServerContext* context, const ResourceIDs* request, Empty* response) {
			appmgr->GetCollectApp()->DelDevice(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTask(ServerContext* context, const ResourceID* request, TaskInfo* response) {
			appmgr->GetCollectApp()->GetTask(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTaskExport(ServerContext* context, const GetTaskExportReq* request, GetTaskExportResp* response) {
			appmgr->GetCollectApp()->GetTaskExport(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response) {
			appmgr->GetCollectApp()->GetTaskCommand(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			appmgr->GetCollectApp()->PostValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostValueKE(ServerContext* context, const PostValueReq* request, PostValueKEResp* response) {
			appmgr->GetCollectApp()->PostValueKE(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response) {
			appmgr->GetCollectApp()->PostStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostControl(ServerContext* context, const PostControlReq* request, Empty* response) {
			appmgr->GetCollectApp()->PostControl(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDevice(ServerContext* context, const ResourceIDs* request, Empty* response) {
			appmgr->GetCollectApp()->PostDevice(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostTask(ServerContext* context, const TaskInfo* request, Empty* response) {
			appmgr->GetCollectApp()->PostTask(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			appmgr->GetCollectApp()->PostDriverSetting(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response) {
			appmgr->GetCollectApp()->PostDriverDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response) {
			appmgr->GetCollectApp()->GetDriverDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response) {
			appmgr->GetCollectApp()->PostDevicePrivate(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetConfigUI(ServerContext* context, const Empty* request, CommonMsg* response) {
			appmgr->GetCollectApp()->GetConfigUI(request, response);
			return Status::OK;
		}

		Status GrpcApp::PushValue(ServerContext* context, const PushValueReq* request, Empty* response) {
			appmgr->GetCollectApp()->PushValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::PullValue(ServerContext* context, const ResourceIDs* request, PullValueResp* response) {
			appmgr->GetCollectApp()->PushValue(request, response);
			return Status::OK;
		}

	} //xboard
} //xbrother
