#pragma once

#include <memory>

#include "internal/app/north/north_impl.h"

namespace xbrother {
	namespace xboard {

		class INorthPlugin {
			public:
				INorthPlugin() {}

				virtual ~INorthPlugin() {}

				virtual int Load() = 0;

				virtual int UnLoad() = 0;

				virtual int CreateNorth(std::shared_ptr<Northor> &northor) = 0;

				virtual const std::string GetVersion() = 0;
		};

	} // namespace xboard
} // namespace xbrother
