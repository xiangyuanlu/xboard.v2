#pragma once

#include <string>
#include <memory>

#include "internal/app/app.h"

namespace xbrother {
	namespace xboard {

		class IAppPlugin {
			public:
				IAppPlugin() {}

				virtual ~IAppPlugin() {}

				virtual int Load() = 0;

				virtual int UnLoad() = 0;

				virtual int CreateApp(std::shared_ptr<IApp> &app) = 0;

				virtual const std::string GetVersion() = 0;
		};

	} // namespace xboard
} // namespace xbrother
