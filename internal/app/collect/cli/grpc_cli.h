#pragma once

#include "internal/pkg/proto/board.grpc.pb.h"

#include "pkg/boarddef/spot_value.h"

#include "third_party/grpc/include/grpcpp/grpcpp.h"

using grpc::Channel;
using board::Board;

namespace xbrother {
	namespace xboard {

		class GrpcCli {
			public:
				GrpcCli();
				GrpcCli(const std::string &ip, const int port);
				~GrpcCli();

			public:
				int PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs);
				int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs);

			public:
				bool IsAlive();

			private:
				std::shared_ptr<Channel> channel_;
				std::unique_ptr<Board::Stub> stub_;
		};

	} // namespace xboard
} // namespace xbrother
