#include "grpc_cli.h"

#include "pkg/boarddef/spot_value.h"

using grpc::ClientContext;
using grpc::Status;
using google::protobuf::Empty;
using board::PushValueReq;

namespace xbrother {
	namespace xboard {

		GrpcCli::GrpcCli() {

		}

		GrpcCli::GrpcCli(const std::string &ip, const int port) {
			std::string target = ip + ":" + std::to_string(port);
			channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
			stub_ = Board::NewStub(channel_);
		}

		GrpcCli::~GrpcCli() {

		}

		int GrpcCli::PushValue(const std::vector<SpotValue> &values) {
			//构造请求参数
			PushValueReq request;
			Empty response;
			for (auto & value : values) {
				SpotValue * sv = request.add_spots();
				sv->set_resource_id(value.resource_id);
				sv->set_value(value.ValueToString()); //是否要修改proto统一value类型为oneof？
				sv->set_time(value.timestamp);
				sv->set_status(value.status);
			}

			//发送rpc请求
			ClientContext context;
			Status status = stub_->PushValue(&context, request, &response);
			if (status.ok()) {
				return SUCCESS_X;
			} else {
				Error("PushValue failed:{}", status.error_message());
				return status.error_code();
			}
		}

		bool GrpcCli::IsAlive() {
			if (channel_->GetState() == GRPC_CHANNEL_SHUTDOWN) {
				return false;
			}
			return true;
		}

	} //xboard
} //xbrother
