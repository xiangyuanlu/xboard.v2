#pragma once

#include <vector>

#include "internal/pkg/broker/broker.h"

namespace xbrother {
	namespace xboard {

		//Process接口函数定义
		typedef int (*INITPROCESSOR_FUNC)();
		typedef int (*FREEPROCESSOR_FUNC)();
#ifdef PUSHDIRECT
		typedef int (*PROCESS_FUNC)(const SpotValue *, const std::vector<SpotValue> *, const IBroker *);
#else
		typedef int (*PROCESS_FUNC)(std::string &, const IBroker *);
#endif

		static const std::vector<std::string> ProcessFuncs = {"InitProcessor", "FreeProcessor", "Process"};

		//处理器，将internal/pkg/processor/processor.h二次封装，同Agent设计
		class Processor {
			public:
				Processor();
				~Processor();

			public:
				int InitProcessor();
				int FreeProcessor();
#ifdef PUSHDIRECT
				int Process(const SpotValue *bv, const std::vector<SpotValue> *svs, const IBroker *broker);
#else
				int Process(std::string &data, const IBroker *broker);
#endif

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITPROCESSOR_FUNC InitProcessor_Handle_;
				FREEPROCESSOR_FUNC FreeProcessor_Handle_;
				PROCESS_FUNC Process_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

