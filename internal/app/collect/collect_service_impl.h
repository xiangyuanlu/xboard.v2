#pragma once

#include "collect.grpc.pb.h"
#include "internal/pkg/config/collectconf.h"

using grpc::ServerContext;
using grpc::Status;
using google::protobuf::Empty;
using collect::ResourceID;
using collect::TestResp;
using collect::ResourceDebugID;
using collect::GetValueResp;
using collect::GetDebugResp;
using collect::GetSpotResp;
using collect::GetStatusResp;
using collect::TaskInfo;
using collect::GetTaskExportReq;
using collect::GetTaskExportResp;
using collect::GetTaskCommandResp;
using collect::PostValueReq;
using collect::PostValueResp;
using collect::PostStatusReq;
using collect::PostControlReq;
using collect::PostDeviceReq;
using collect::PostDriverSettingReq;
using collect::PostDriverSettingResp;
using collect::PostDriverDebugReq;
using collect::GetDriverDebugResp;
using collect::PostDevicePrivateReq;
using collect::CommonMsg;

namespace xbrother {
	namespace xboard {

		class CollectServiceImpl final : public collect::Service {
			public:
				bool Init(const std::shared_ptr<CollectConf> &cfg);
				void Shutdown() override;

				Status GetTest(ServerContext* context, const ResourceID* request, TestResp* response);
				Status GetValue(ServerContext* context, const ResourceDebugID* request, GetValueResp* response);
				Status GetValueKE(ServerContext* context, const ResourceDebugID* request, GetValueResp* response);
				Status GetDebug(ServerContext* context, const ResourceDebugID* request, GetDebugResp* response);
				Status GetSpot(ServerContext* context, const ResourceID* request, GetSpotResp* response);
				Status GetStatus(ServerContext* context, const ResourceID* request, GetStatusResp* response);
				Status DelDevice(ServerContext* context, const ResourceID* request, Empty* response);
				Status GetTask(ServerContext* context, const ResourceID* request, TaskInfo* response);
				Status GetTaskExport(ServerContext* context, const GetTaskExportReq* request, GetTaskExportResp* response);
				Status GetTaskCommand(ServerContext* context, const ResourceID* request, GetTaskCommandResp* response);
				Status PostValue(ServerContext* context, const PostValueReq* request, PostValueResp* response);
				Status PostValueKE(ServerContext* context, const PostValueReq* request, PostValueResp* response);
				Status PostStatus(ServerContext* context, const PostStatusReq* request, Empty* response);
				Status PostControl(ServerContext* context, const PostControlReq* request, Empty* response);
				Status PostDevice(ServerContext* context, const PostDeviceReq* request, Empty* response);
				Status PostTask(ServerContext* context, const TaskInfo* request, Empty* response);
				Status PostDriverSetting(ServerContext* context, const PostDriverSettingReq* request, PostDriverSettingResp* response);
				Status PostDriverDebug(ServerContext* context, const PostDriverDebugReq* request, Empty* response);
				Status GetDriverDebug(ServerContext* context, const ResourceDebugID* request, GetDriverDebugResp* response);
				Status PostDevicePrivate(ServerContext* context, const PostDevicePrivateReq* request, CommonMsg* response);
		};

	} //namespace xboard
} //namespace xbrother

