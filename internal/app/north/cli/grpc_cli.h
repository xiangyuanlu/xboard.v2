#pragma once

#include "internal/pkg/proto/north/north.grpc.pb.h"

#include "pkg/boarddef/spot_value.h"

#include "third_party/grpc/include/grpcpp/grpcpp.h"

using grpc::Channel;
using internal::pkg::proto::north::North;

namespace xbrother {
	namespace xboard {

		class NorthGrpcCli {
			public:
				NorthGrpcCli();
				NorthGrpcCli(const std::string &ip, const int port);
				~NorthGrpcCli();

			public:
				int GetSnapValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values);
				int GetHistoryValue(const std::vector<std::string> &ids, uint64_t begin, uint64_t end,
						std::unordered_map<std::string, std::vector<SpotValue>> &res2values);
				int Control(const std::string &spot_id, const std::string &value);

			public:
				bool IsAlive();

			private:
				std::shared_ptr<Channel> channel_;
				std::unique_ptr<North::Stub> stub_;
		};

	} // namespace xboard
} // namespace xbrother
