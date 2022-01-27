#pragma once

#include "internal/pkg/proto/collect/collect.grpc.pb.h"

#include "pkg/boarddef/spot_value.h"

#include "third_party/grpc/include/grpcpp/grpcpp.h"

using grpc::Channel;
using internal::pkg::proto::collect::Collect;

namespace xbrother {
	namespace xboard {

		class CollectGrpcCli {
			public:
				CollectGrpcCli();
				CollectGrpcCli(const std::string &ip, const int port);
				~CollectGrpcCli();

			public:
				int PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs);
				int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs);
				int Control(const std::string &spot_id, const std::string &value);

			public:
				bool IsAlive();

			private:
				std::shared_ptr<Channel> channel_;
				std::unique_ptr<Collect::Stub> stub_;
		};

	} // namespace xboard
} // namespace xbrother
