#pragma once

#include <vector>

#include "internal/pkg/processor/processor.h"

namespace xbrother {
	namespace xboard {

		//Process接口函数定义
		typedef int (*INITPROCESSOR_FUNC)();
		typedef int (*FREEPROCESSOR_FUNC)();
		typedef int (*PROCESS_FUNC)(std::string &, std::shared_ptr<IBroker> &);

		constexpr static const std::vector<std::string> ProcessFuncs = {"InitProcessor", "FreeProcessor", "Process"};

		//处理器，将pkg/boarddef/processor.h二次封装，同Agent设计
		class Processor {
			public:
				Processor();
				~Processor();

			public:
				int InitProcessor();
				int FreeProcessor();
				int Process(std::string &data, const std::shared_ptr<IBroker> &broker);

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITPROCESSOR_FUNC InitProcessor_Handle_;
				FREEPROCESSOR_FUNC FreeProcessor_Handle_;
				PROCESS_FUNC Process_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

