#include "collect_service_impl.h"

namespace xbrother {
	namespace xboard {

		bool CollectServiceImpl::Init(const std::shared_ptr<CollectConf> &cfg) {
			//启动grpc服务前初始化好AgentManager
			return AgentManager::GetInstance().Init(cfg);
		}

		void CollectServiceImpl::Shutdown() {
			//释放AgentManger后再关闭grpc服务
			AgentManager::GetInstance().Destroy();
			collect::Service::Shutdown();
		}

		Status CollectServiceImpl::GetTest(ServerContext* context, const ResourceID* request, TestResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetValue(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetValueKE(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetStatus(ServerContext* context, const ResourceID* request, GetStatusResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::DelDevice(ServerContext* context, const ResourceID* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetTask(ServerContext* context, const ResourceID* request, TaskInfo* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetTaskExport(ServerContext* context, const GetTaskExportReq* request, GetTaskExportResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostValueKE(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostControl(ServerContext* context, const PostControlReq* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostDevice(ServerContext* context, const PostDeviceReq* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostTask(ServerContext* context, const TaskInfo* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response) {
			return Status::OK;
		}

		Status CollectServiceImpl::PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response) {
			return Status::OK;
		}

	}
}
