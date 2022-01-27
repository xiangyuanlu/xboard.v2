#include "internal/app/collect/cli/grpc_cli.h"

#include "internal/pkg/util/valuetrans.h"

#include "pkg/error/error_code.h"

#include "pkg/util/log/log.h"

using grpc::ClientContext;
using grpc::Status;
using google::protobuf::Empty;
using internal::pkg::proto::collect::PushValueReq;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::PostControlReq;

namespace xbrother {
	namespace xboard {

		CollectGrpcCli::CollectGrpcCli() {
		}

		CollectGrpcCli::CollectGrpcCli(const std::string &ip, const int port) {
			std::string target = ip + ":" + std::to_string(port);
			channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
			stub_ = Collect::NewStub(channel_);
		}

		CollectGrpcCli::~CollectGrpcCli() {
		}

		int CollectGrpcCli::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			//构造请求参数
			PushValueReq request;
			SpotValue_Agent2Proto(bv, request.mutable_board());
			for (auto & value : svs) {
				SpotValue_Agent2Proto(value, request.add_spots());
			}

			//发送rpc请求
			Empty response;
			ClientContext context;
			Status status = stub_->PushValue(&context, request, &response);
			if (status.ok()) {
				return SUCCESS_X;
			} else {
				Error("PushValue failed:{}", status.error_message());
				return status.error_code();
			}
		}

		int CollectGrpcCli::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
			//构造请求参数
			ResourceIDs request;
			for (auto & id : ids) {
				request.add_resource_id(id);
			}

			//发送rpc请求
			PullValueResp response;
			ClientContext context;
			Status status = stub_->PullValue(&context, request, &response);
			if (status.ok()) {
				//转成Agent内部结构
				int size = response.spots_size();
				svs.resize(size);
				for (int i = 0; i < size; ++i) {
					SpotValue_Proto2Agent(response.spots(i), &svs[i]);
				}

				return SUCCESS_X;
			} else {
				Error("PullValue failed:{}", status.error_message());
				return status.error_code();
			}
		}

		int CollectGrpcCli::Control(const std::string &spot_id, const std::string &value) {
			//构造请求参数
			PostControlReq request;
			request.set_resource_id(spot_id);
			request.set_value(value);

			//发送rpc请求
			Empty response;
			ClientContext context;
			Status status = stub_->PostControl(&context, request, &response);
			if (status.ok()) {
				return SUCCESS_X;
			} else {
				Error("Control failed:{}", status.error_message());
				return status.error_code();
			}
		}

		bool CollectGrpcCli::IsAlive() {
			//获取状态时如果channel是idle不去连接
			if (channel_->GetState(false) == GRPC_CHANNEL_SHUTDOWN) {
				return false;
			}
			return true;
		}

	} // namespace xboard
} // namespace xbrother
