#include "internal/app/grpc/grpc_app.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "third_party/grpc/include/grpcpp/server_builder.h"

#include "internal/pkg/env/env.h"
#include "configs/config_json.h"

using grpc::ServerBuilder;

namespace xbrother {
	namespace xboard {

		GrpcApp * GrpcApp::g_pGrpcApp = new GrpcApp;

		GrpcApp::GrpcApp() : appmgr(nullptr), isStarted(false) {
		}

		GrpcApp::~GrpcApp() {
			Stop();
		}

		GrpcApp * GrpcApp::GetInstance() {
			return g_pGrpcApp;
		}

		int GrpcApp::Init(IAppContext * context) {
			if (context == nullptr) {
				Error("context is null");
				return PARAMS_ERROR;
			}

			//根据环境配置组合生成grpc服务配置
			appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast AppManager failed");
				return PARAMS_ERROR;
			}
			AppConf * appConf = appmgr->GetAppConfByName("grpc");
			if (!appConf) {
				Error("GetAppConfByName grpc return null");
				return PARAMS_ERROR;
			}
			xbrother::EnvVar::GetInstance()->CombineConf<GrpcConf>(appConf->conf, grpc_json, cfg_);

			if (cfg_->ip.empty() || cfg_->port < 0) {
				Error("grpc ip:{} port:{} params err", cfg_->ip, cfg_->port);
				return PARAMS_ERROR;
			}

			return SUCCESS_X;
		}

		int GrpcApp::Start() {
			if (!isStarted) {
				//grpc网络服务地址
				char buf[64] = {0};
				snprintf(buf, sizeof(buf), "%s:%d", cfg_->ip.c_str(), cfg_->port);

				//启动grpc服务
				ServerBuilder builder;
				builder.AddListeningPort(std::string(buf), grpc::InsecureServerCredentials());
				builder.RegisterService(this);
				grpc_server_ = builder.BuildAndStart();
				if (grpc_server_ == nullptr) {
					Error("BuildAndStart grpc server failed");
					return GRPC_BINDSTART_ERROR;
				}

				//以独立的线程运行
				Info("grpc app started success ip:{} port:{}", cfg_->ip, cfg_->port);
				std::thread tm([&]{ grpc_server_->Wait(); });
				grpc_main_thread_.swap(tm);
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int GrpcApp::Stop() {
			//grpc优雅退出
			if (isStarted) {
				grpc_server_->Shutdown();
				grpc_main_thread_.join();
				Info("grpc app stopped success");
				isStarted = false;
			}
			return SUCCESS_X;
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
			getCollectApp()->GetTest(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetValue(ServerContext* context, const ResourceID* request, GetValueResp* response) {
			getCollectApp()->GetValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetValueKE(ServerContext* context, const ResourceID* request, GetValueKEResp* response) {
			getCollectApp()->GetValueKE(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response) {
			getCollectApp()->GetDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response) {
			getCollectApp()->GetSpot(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetStatus(ServerContext* context, const ResourceIDs* request, GetStatusResp* response) {
			getCollectApp()->GetStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::DelDevice(ServerContext* context, const ResourceIDs* request, Empty* response) {
			getCollectApp()->DelDevice(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTask(ServerContext* context, const ResourceID* request, CommonMsg* response) {
			getCollectApp()->GetTask(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response) {
			getCollectApp()->GetTaskCommand(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			getCollectApp()->PostValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostValueKE(ServerContext* context, const PostValueReq* request, PostValueKEResp* response) {
			getCollectApp()->PostValueKE(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response) {
			getCollectApp()->PostStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostControl(ServerContext* context, const PostControlReq* request, Empty* response) {
			getCollectApp()->PostControl(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDevice(ServerContext* context, const ResourceIDs* request, Empty* response) {
			getCollectApp()->PostDevice(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostTask(ServerContext* context, const TaskInfo* request, Empty* response) {
			getCollectApp()->PostTask(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			getCollectApp()->PostDriverSetting(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response) {
			getCollectApp()->PostDriverDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response) {
			getCollectApp()->GetDriverDebug(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response) {
			getCollectApp()->PostDevicePrivate(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetConfigUI(ServerContext* context, const Empty* request, CommonMsg* response) {
			getCollectApp()->GetConfigUI(request, response);
			return Status::OK;
		}

		Status GrpcApp::PushValue(ServerContext* context, const PushValueReq* request, Empty* response) {
			getCollectApp()->PushValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::PullValue(ServerContext* context, const ResourceIDs* request, PullValueResp* response) {
			getCollectApp()->PullValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetXnorthList(ServerContext* context, const Empty* request, XnorthConfigList* response) {
			getNorthApp()->GetXnorthList(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostXnorth(ServerContext* context, const XnorthConfig* request, XnorthConfig* response) {
			getNorthApp()->PostXnorth(request, response);
			return Status::OK;
		}

		Status GrpcApp::DelXnorth(ServerContext* context, const XnorthOption* request, Empty* response) {
			getNorthApp()->DelXnorth(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostXnorthStatus(ServerContext* context, const PostXnorthStatusReq* request, Empty* response) {
			getNorthApp()->PostXnorthStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetSnapValue(ServerContext* context, const ResourceIDs* request, PullValueResp* response) {
			getNorthApp()->GetSnapValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetHistoryValue(ServerContext* context, const GetHistoryValueReq* request, GetHistoryValueResp* response) {
			getNorthApp()->GetHistoryValue(request, response);
			return Status::OK;
		}

		Status GrpcApp::Control(ServerContext* context, const PostControlReq* request, Empty* response) {
			getNorthApp()->Control(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetStrategyList(ServerContext* context, const GetStrategyListReq* request, GetStrategyListResp* response) {
			getStrategyApp()->GetStrategyList(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetStrategyContent(ServerContext* context, const StrategyName* request, StrategyContent* response) {
			getStrategyApp()->GetStrategyContent(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostStrategyContent(ServerContext* context, const StrategyContent* request, Empty* response) {
			getStrategyApp()->PostStrategyContent(request, response);
			return Status::OK;
		}

		Status GrpcApp::DelStrategy(ServerContext* context, const StrategyNames* request, Empty* response) {
			getStrategyApp()->DelStrategy(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostStrategyStatus(ServerContext* context, const PostStrategyStatusReq* request, Empty* response) {
			getStrategyApp()->PostStrategyStatus(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostStrategyRun(ServerContext* context, const StrategyName* request, PostStrategyRunResp* response) {
			getStrategyApp()->PostStrategyRun(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetHistoryData(ServerContext* context, const GetHistoryDataReq* request, GetHistoryDataResp* response) {
			getTsdbApp()->GetHistoryData(request, response);
			return Status::OK;
		}

		Status GrpcApp::GetTsdbConfig(ServerContext* context, const Empty* request, GetTsdbConfigResp* response) {
			getTsdbApp()->GetTsdbConfig(request, response);
			return Status::OK;
		}

		Status GrpcApp::PostTsdbConfig(ServerContext* context, const PostTsdbConfigReq* request, Empty* response) {
			getTsdbApp()->PostTsdbConfig(request, response);
			return Status::OK;
		}

		CollectApp * GrpcApp::getCollectApp() {
			auto app = appmgr->GetAppByName("collect");
			if (app == nullptr) {
				return nullptr;
			}
			return dynamic_cast<CollectApp*>(app.get());
		}

		NorthApp * GrpcApp::getNorthApp() {
			auto app = appmgr->GetAppByName("north");
			if (app == nullptr) {
				return nullptr;
			}
			return dynamic_cast<NorthApp*>(app.get());
		}

		StrategyApp * GrpcApp::getStrategyApp() {
			auto app = appmgr->GetAppByName("strategy");
			if (app == nullptr) {
				return nullptr;
			}
			return dynamic_cast<StrategyApp*>(app.get());
		}

		TsdbApp * GrpcApp::getTsdbApp() {
			auto app = appmgr->GetAppByName("tsdb");
			if (app == nullptr) {
				return nullptr;
			}
			return dynamic_cast<TsdbApp*>(app.get());
		}

		IApp * CreateApp() {
			return GrpcApp::GetInstance();
		}

	} // namespace xboard
} // namespace xbrother
