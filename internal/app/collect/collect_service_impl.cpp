#include "collect_service_impl.h"
#include "agent_manager.h"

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
			return AgentManager::GetInstance().GetTest(request, response);
		}

		Status CollectServiceImpl::GetValue(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			return AgentManager::GetInstance().GetValue(request, response);
		}

		Status CollectServiceImpl::GetValueKE(ServerContext* context, const ResourceDebugID* request, GetValueResp* response) {
			return AgentManager::GetInstance().GetValueKE(request, response);
		}

		Status CollectServiceImpl::GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response) {
			return AgentManager::GetInstance().GetDebug(request, response);
		}

		Status CollectServiceImpl::GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response) {
			return AgentManager::GetInstance().GetSpot(request, response);
		}

		Status CollectServiceImpl::GetStatus(ServerContext* context, const ResourceID* request, GetStatusResp* response) {
			return AgentManager::GetInstance().GetStatus(request, response);
		}

		Status CollectServiceImpl::DelDevice(ServerContext* context, const ResourceID* request, Empty* response) {
			return AgentManager::GetInstance().DelDevice(request, response);
		}

		Status CollectServiceImpl::GetTask(ServerContext* context, const ResourceID* request, TaskInfo* response) {
			return AgentManager::GetInstance().GetTask(request, response);
		}

		Status CollectServiceImpl::GetTaskExport(ServerContext* context, const GetTaskExportReq* request, GetTaskExportResp* response) {
			return AgentManager::GetInstance().GetTaskExport(request, response);
		}

		Status CollectServiceImpl::GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response) {
			return AgentManager::GetInstance().GetTaskCommand(request, response);
		}

		Status CollectServiceImpl::PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			return AgentManager::GetInstance().PostValue(request, response);
		}

		Status CollectServiceImpl::PostValueKE(ServerContext* context, const PostValueReq* request, PostValueResp* response) {
			return AgentManager::GetInstance().PostValueKE(request, response);
		}

		Status CollectServiceImpl::PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response) {
			return AgentManager::GetInstance().PostStatus(request, response);
		}

		Status CollectServiceImpl::PostControl(ServerContext* context, const PostControlReq* request, Empty* response) {
			return AgentManager::GetInstance().PostControl(request, response);
		}

		Status CollectServiceImpl::PostDevice(ServerContext* context, const PostDeviceReq* request, Empty* response) {
			return AgentManager::GetInstance().PostDevice(request, response);
		}

		Status CollectServiceImpl::PostTask(ServerContext* context, const TaskInfo* request, Empty* response) {
			return AgentManager::GetInstance().PostTask(request, response);
		}

		Status CollectServiceImpl::PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response) {
			return AgentManager::GetInstance().PostDriverSetting(request, response);
		}

		Status CollectServiceImpl::PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response) {
			return AgentManager::GetInstance().PostDriverDebug(request, response);
		}

		Status CollectServiceImpl::GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response) {
			return AgentManager::GetInstance().GetDriverDebug(request, response);
		}

		Status CollectServiceImpl::PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response) {
			return AgentManager::GetInstance().PostDevicePrivate(request, response);
		}

	}
}
