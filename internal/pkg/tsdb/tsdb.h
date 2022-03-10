#pragma once

#include <vector>
#include <unordered_map>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {

	class ITsdb {
		public:
			ITsdb () {}

			virtual ~ITsdb () {}

			virtual int GetHistoryData(const std::vector<std::string> &ids, uint64_t begin, uint64_t end,
					std::unordered_map<std::string, std::vector<SpotValue>> &res2values) = 0;
	};

} // namespace xbrother
