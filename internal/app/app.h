#pragma once

#include <string>

#include "internal/appcontext.h"

namespace xbrother {

	class IApp {
		public:
			IApp() {}

			virtual ~IApp() {}

			virtual int Init(IAppContext * context) = 0;

			virtual int Start() = 0;

			virtual int Stop() = 0;

			virtual std::string GetName() = 0;

			virtual std::string GetVersion() = 0;
	};

} // namespace xbrother
