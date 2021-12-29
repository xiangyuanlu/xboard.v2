#pragma once

#include "board.grpc.pb.h"

namespace xbrother {
	namespace xboard {

		class GrpcCli {
			public:
				GrpcCli();
				GrpcCli(const std::string &ip, const int port);
				~GrpcCli();

			public:
				int PushValue(const std::vector<SpotValue> &values);

			public:
				bool IsAlive();
		
			private:
				std::shared_ptr<Channel> channel_;
				std::unique_ptr<Board::Stub> stub_;
		};

	} //xboard
} //xbrother
