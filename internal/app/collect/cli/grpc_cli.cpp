#include "internal/app/collect/cli/grpc_cli.h"

#include "internal/pkg/util/valuetrans.h"

#include "pkg/error/error_code.h"

#include "pkg/util/log/log.h"

using grpc::ClientContext;
using grpc::Status;
using google::protobuf::Empty;
using collect::PushValueReq;
using common::ResourceIDs;
using common::PullValueResp;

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
			int ret = SpotValue_Agent2Proto(bv, request.mutable_board());
			if (ret != SUCCESS_X) return ret;
			for (auto & value : svs) {
				int ret = SpotValue_Agent2Proto(value, request.add_spots());
				if (ret != SUCCESS_X) return ret;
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
				int ret = 0;
				int size = response.spots_size();
				svs.resize(size);
				for (int i = 0; i < size; ++i) {
					ret = SpotValue_Proto2Agent(response.spots(i), &svs[i]);
					if (ret != SUCCESS_X) return ret;
				}

				return SUCCESS_X;
			} else {
				Error("PullValue failed:{}", status.error_message());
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
