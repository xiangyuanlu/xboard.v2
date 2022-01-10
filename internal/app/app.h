#pragma once

#include <string>

#include "internal/appmgr/appmgr.h"

namespace xbrother {

	class IApp {
		public:
			IApp() {};

			virtual ~IApp() {};

			virtual bool Init(IAppContext * context) = 0;

			virtual bool Start() = 0;

			virtual bool Stop() = 0;

			virtual std::string GetName() = 0;

			virtual std::string GetVersion() = 0;
	};

} //xbrother
