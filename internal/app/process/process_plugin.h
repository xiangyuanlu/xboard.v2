#pragma once

#include <string>
#include <memory>

#include "internal/pkg/config/processorsconf.h"

#include "process_impl.h"

namespace xbrother {
	namespace xboard {

		class IProcessPlugin {
			public:
				IProcessPlugin() {};

				virtual ~IProcessPlugin() {};

				virtual int Load() = 0;

				virtual int UnLoad() = 0;

				virtual int CreateProcessor(std::shared_ptr<Processor> &processor) = 0;

				virtual const std::string GetVersion() = 0;
		};

	} // namespace xboard
} // namespace xbrother
