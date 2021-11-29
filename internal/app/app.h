//
// Created by zhangyongchang on 2020/3/2.
//

#ifndef XBOARD_APP_H
#define XBOARD_APP_H

#include <string>
#include <memory>

#include "internal/appcontext.h"

namespace xbrother {

	class IApp {
		public:
			IApp() {};

			virtual ~IApp() {};

			virtual bool Init(const std::shared_ptr<IAppContext> &context) = 0;

			virtual bool Start() = 0;

			virtual bool Stop() = 0;

			virtual std::string GetName() = 0;

			virtual std::string GetVersion() = 0;
	};

} //xbrother
#endif //XBOARD_APP_H
