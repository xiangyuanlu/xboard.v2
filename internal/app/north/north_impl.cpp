#include "internal/app/north/north_impl.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		Northor::Northor() :
			InitNorth_Handle_(nullptr),
			FreeNorth_Handle_(nullptr),
			AddOption_Handle_(nullptr),
			UpdateOption_Handle_(nullptr),
			DeleteOption_Handle_(nullptr),
			UpdateTemplateNorth_Handle_(nullptr),
			GetConfigUINorth_Handle_(nullptr),
			PushValue_Handle_(nullptr),
			StartOption_Handle_(nullptr),
			StopOption_Handle_(nullptr),
			IsBreakResume_Handle_(nullptr),
			TestConnectionNorth_Handle_(nullptr),
			DebugConnectionNorth_Handle_(nullptr),
			AdvanceRPCNorth_Handle_(nullptr) {
			}

		Northor::~Northor() {
		}

		int Northor::InitNorth(INorthPlatform * pl) {
			if (!InitNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return InitNorth_Handle_(pl);
		}

		int Northor::FreeNorth() {
			if (!FreeNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return FreeNorth_Handle_();
		}

		int Northor::AddOption(const XnorthOption &option) {
			if (!AddOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return AddOption_Handle_(option);
		}

		int Northor::UpdateOption(const XnorthOption &option) {
			if (!UpdateOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return UpdateOption_Handle_(option);
		}

		int Northor::DeleteOption(const XnorthOption &option) {
			if (!DeleteOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return DeleteOption_Handle_(option);
		}

		int Northor::UpdateTemplateNorth() {
			if (!UpdateTemplateNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return UpdateTemplateNorth_Handle_();
		}

		int Northor::GetConfigUINorth(const std::string &protocol, std::string &params) {
			if (!GetConfigUINorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return GetConfigUINorth_Handle_(protocol, params);
		}

		int Northor::PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotValue) {
			if (!PushValue_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return PushValue_Handle_(boardInfo, spotValue);
		}

		int Northor::StartOption(const XnorthOption &option) {
			if (!StartOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return StartOption_Handle_(option);
		}

		int Northor::StopOption(const XnorthOption &option) {
			if (!StopOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return StopOption_Handle_(option);
		}

		bool Northor::IsBreakResume() {
			if (!IsBreakResume_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return IsBreakResume_Handle_();
		}

		int Northor::TestConnectionNorth(const XnorthOption &option, std::vector<int> &error_codes) {
			if (!TestConnectionNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return TestConnectionNorth_Handle_(option, error_codes);
		}

		int Northor::DebugConnectionNorth(const XnorthOption &option, std::string &logs) {
			if (!DebugConnectionNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return DebugConnectionNorth_Handle_(option, logs);
		}

		int Northor::AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result) {
			if (!AdvanceRPCNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return AdvanceRPCNorth_Handle_(option, url, params, result);
		}

		void Northor::SetFunc(const std::string &func, void * handle) {
			if (func == "InitNorth") {
				InitNorth_Handle_ = (INITNORTH_FUNC)handle;
			} else if (func == "FreeNorth") {
				FreeNorth_Handle_ = (FREENORTH_FUNC)handle;
			} else if (func == "AddOption") {
				AddOption_Handle_ = (ADDOPTION_FUNC)handle;
			} else if (func == "UpdateOption") {
				UpdateOption_Handle_ = (UPDATEOPTION_FUNC)handle;
			} else if (func == "DeleteOption") {
				DeleteOption_Handle_ = (DELETEOPTION_FUNC)handle;
			} else if (func == "UpdateTemplateNorth") {
				UpdateTemplateNorth_Handle_ = (UPDATETEMPLATENORTH_FUNC)handle;
			} else if (func == "GetConfigUINorth") {
				GetConfigUINorth_Handle_ = (GETCONFIGUINORTH_FUNC)handle;
			} else if (func == "PushValue") {
				PushValue_Handle_ = (PUSHVALUE_FUNC)handle;
			} else if (func == "StartOption") {
				StartOption_Handle_ = (STARTOPTION_FUNC)handle;
			} else if (func == "StopOption") {
				StopOption_Handle_ = (STOPOPTION_FUNC)handle;
			} else if (func == "IsBreakResume") {
				IsBreakResume_Handle_ = (ISBREAKRESUME_FUNC)handle;
			} else if (func == "TestConnectionNorth") {
				TestConnectionNorth_Handle_ = (TESTCONNECTIONNORTH_FUNC)handle;
			} else if (func == "DebugConnectionNorth") {
				DebugConnectionNorth_Handle_ = (DEBUGCONNECTIONNORTH_FUNC)handle;
			} else if (func == "AdvanceRPCNorth") {
				AdvanceRPCNorth_Handle_ = (ADVANCERPCNORTH_FUNC)handle;
			}
		}

	} //namespace xboard
} // namespace xbrother

