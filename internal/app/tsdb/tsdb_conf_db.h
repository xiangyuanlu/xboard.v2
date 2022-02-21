#pragma once

#include "internal/pkg/config/tsdbconf.h"

namespace xbrother {
	namespace xboard {

		class ITsdbConfDB {
			public:
				ITsdbConfDB() {}

				virtual ~ITsdbConfDB() {}

				virtual int Init(const std::string &conf) = 0;

				virtual int UpdateConf(const StorageDynamicConf &dynamicConf) = 0;

				virtual int GetConf(StorageDynamicConf &dynamicConf) = 0;
		};

	} // namespace xboard
} // namespace xbrother
