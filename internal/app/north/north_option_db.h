#pragma once

#include <unordered_map>

#include "internal/pkg/proto/north/north.pb.h"

using internal::pkg::proto::north::XnorthOption;

namespace xbrother {
	namespace xboard {

		class INorthOptionDB {
			public:
				INorthOptionDB() {}

				virtual ~INorthOptionDB() {}

				virtual int Init(const std::string &conf) = 0;

				virtual int GetAllOption(std::unordered_map<std::string, XnorthOption> &options) = 0;

				virtual int UpdateOption(const std::string &id, const XnorthOption &option) = 0;

				virtual int DeleteOption(const std::string &id) = 0;
		};

	} // namespace xboard
} // namespace xbrother
