#pragma once

#include <string>
#include <memory>

#include "internal/pkg/config/processorsconf.h"

#include "process_impl.h"

namespace xbrother {
	namespace xboard {

		class IProcessPlugin {
			public:
				IProcessPlugin(const std::string &plugin_path, ProcessorConf *cfg) {};

				virtual ~IProcessPlugin() {};

				virtual bool Load() = 0;

				virtual bool UnLoad() = 0;

				virtual bool CreateProcessor(std::shared_ptr<Processor> &processor) = 0;

				virtual const std::string &GetVersion() const = 0;
		};

	} // namespace xboard
} // namespace xbrother
