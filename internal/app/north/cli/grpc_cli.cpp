#include "internal/app/north/cli/grpc_cli.h"

#include "internal/pkg/util/valuetrans.h"

#include "pkg/error/error_code.h"

#include "pkg/util/log/log.h"

using grpc::ClientContext;
using grpc::Status;
using google::protobuf::Empty;
using internal::pkg::proto::north::GetHistoryValueReq;
using internal::pkg::proto::north::GetHistoryValueResp;
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::PullValueResp;
using internal::pkg::proto::common::PostControlReq;

namespace xbrother {
	namespace xboard {

		NorthGrpcCli::NorthGrpcCli() {
		}

		NorthGrpcCli::NorthGrpcCli(const std::string &ip, const int port) {
			std::string target = ip + ":" + std::to_string(port);
			channel_ = grpc::CreateChannel(target, grpc::InsecureChannelCredentials());
			stub_ = North::NewStub(channel_);
		}

		NorthGrpcCli::~NorthGrpcCli() {
		}

		int NorthGrpcCli::GetSnapValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
			//构造请求参数
			ResourceIDs request;
			for (auto & id : ids) {
				request.add_resource_id(id);
			}

			//发送rpc请求
			PullValueResp response;
			ClientContext context;
			Status status = stub_->GetSnapValue(&context, request, &response);
			if (status.ok()) {
				//转成Agent内部结构
				int size = response.spots_size();
				values.resize(size);
				for (int i = 0; i < size; ++i) {
					SpotValue_Proto2Agent(response.spots(i), &values[i]);
				}

				return SUCCESS_X;
			} else {
				Error("GetValue failed:{}", status.error_message());
				return status.error_code();
			}
		}

		int NorthGrpcCli::GetHistoryValue(std::vector<std::string> &ids, uint64_t begin, uint64_t end,
				std::unordered_map<std::string, std::vector<SpotValue>> &res2values) {
			//构造请求参数
			GetHistoryValueReq request;
			for (auto & id : ids) {
				request.add_resource_id(id);
			}
			request.set_begin(begin);
			request.set_end(end);

			//发送rpc请求
			GetHistoryValueResp response;
			ClientContext context;
			Status status = stub_->GetHistoryValue(&context, request, &response);
			if (status.ok()) {
				//转成返回结构
				for (auto & pr : response.res2values()) {
					auto it = res2values.find(pr.first);
					if (it == res2values.end()) {
						res2values[pr.first] = std::vector<SpotValue>();
						it = res2values.find(pr.first);
					}

					SpotValue sv;
					int size = pr.second.spots_size();
					for (int i = 0; i < size; ++i) {
						SpotValue_Proto2Agent(pr.second.spots(i), &sv);
						it->second.emplace_back(sv);
					}
				}

				return SUCCESS_X;
			} else {
				Error("GetHistoryValue failed:{}", status.error_message());
				return status.error_code();
			}
		}

		int NorthGrpcCli::Control(const std::string &spot_id, const std::string &value) {
			//构造请求参数
			PostControlReq request;
			request.set_resource_id(spot_id);
			request.set_value(value);

			//发送rpc请求
			Empty response;
			ClientContext context;
			Status status = stub_->Control(&context, request, &response);
			if (status.ok()) {
				return SUCCESS_X;
			} else {
				Error("Control failed:{}", status.error_message());
				return status.error_code();
			}
		}

		bool NorthGrpcCli::IsAlive() {
			//获取状态时如果channel是idle不去连接
			if (channel_->GetState(false) == GRPC_CHANNEL_SHUTDOWN) {
				return false;
			}
			return true;
		}

	} // namespace xboard
} // namespace xbrother
