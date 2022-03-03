#include "internal/app/process/process_impl.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		Processor::Processor() :
			InitProcessor_Handle_(nullptr),
			FreeProcessor_Handle_(nullptr),
			Process_Handle_(nullptr) {
			}

		Processor::~Processor() {
		}

		int Processor::InitProcessor() {
			if (!InitProcessor_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return InitProcessor_Handle_();
		}

		int Processor::FreeProcessor() {
			if (!FreeProcessor_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return FreeProcessor_Handle_();
		}

#ifdef PUSHDIRECT
		int Processor::Process(const SpotValue *bv, const std::vector<SpotValue> *svs, const IBroker *broker) {
			if (!Process_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return Process_Handle_(bv, svs, broker);
		}
#else
		int Processor::Process(std::string &data, const IBroker *broker) {
			if (!Process_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return Process_Handle_(data, broker);
		}
#endif

		void Processor::SetFunc(const std::string &func, void * handle) {
			if (func == "InitProcessor") {
				InitProcessor_Handle_ = (INITPROCESSOR_FUNC)handle;
			} else if (func == "FreeProcessor") {
				FreeProcessor_Handle_ = (FREEPROCESSOR_FUNC)handle;
			} else if (func == "Process") {
				Process_Handle_ = (PROCESS_FUNC)handle;
			}
		}

	} //namespace xboard
} // namespace xbrother

