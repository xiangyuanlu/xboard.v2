#include "internal/app/north/north_impl.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		North::North() :
			InitNorth_Handle_(nullptr),
			FreeNorth_Handle_(nullptr),
			AddOption_Handle_(nullptr),
			UpdateOption_Handle_(nullptr),
			DeleteOption_Handle_(nullptr),
			UpdateTemplate_Handle_(nullptr),
			GetConfigUI_Handle_(nullptr),
			PushValue_Handle_(nullptr),
			StartOption_Handle_(nullptr),
			StopOption_Handle_(nullptr),
			TestConnection_Handle_(nullptr),
			DebugConnection_Handle_(nullptr),
			AdvanceRPC_Handle_(nullptr) {
			}

		North::~North() {
		}

		int North::InitNorth(INorthPlatform * pl) {
			if (!InitNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return InitNorth_Handle_(pl);
		}

		int North::FreeNorth() {
			if (!FreeNorth_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return FreeNorth_Handle_();
		}

		int North::AddOption(const XnorthOption &option) {
			if (!AddOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return AddOption_Handle_(option);
		}

		int North::UpdateOption(const XnorthOption &option) {
			if (!UpdateOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return UpdateOption_Handle_(option);
		}

		int North::DeleteOption(const XnorthOption &option) {
			if (!DeleteOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return DeleteOption_Handle_(option);
		}

		int North::UpdateTemplate() {
			if (!UpdateTemplate_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return UpdateTemplate_Handle_();
		}

		int North::GetConfigUI(const std::string &protocol, std::string &params) {
			if (!GetConfigUI_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return GetConfigUI_Handle_(protocol, params);
		}

		int North::PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotValue) {
			if (!PushValue_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return PushValue_Handle_(boardInfo, spotValue);
		}

		int North::StartOption(const XnorthOption &option) {
			if (!StartOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return StartOption_Handle_(option);
		}

		int North::StopOption(const XnorthOption &option) {
			if (!StopOption_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return StopOption_Handle_(option);
		}

		int North::TestConnection(const XnorthOption &option, std::vector<int> &error_codes) {
			if (!TestConnection_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return TestConnection_Handle_(option, error_codes);
		}

		int North::DebugConnection(const XnorthOption &option, std::string &logs) {
			if (!DebugConnection_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return DebugConnection_Handle_(option, logs);
		}

		int North::AdvanceRPC(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result) {
			if (!AdvanceRPC_Handle_) {
				return NOT_EXIST_ERROR;
			}

			return AdvanceRPC_Handle_(option, url, params, result);
		}

		void North::SetFunc(const std::string &func, void * handle) {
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
			} else if (func == "UpdateTemplate") {
				UpdateTemplate_Handle_ = (UPDATETEMPLATE_FUNC)handle;
			} else if (func == "GetConfigUI") {
				GetConfigUI_Handle_ = (GETCONFIGUI_FUNC)handle;
			} else if (func == "PushValue") {
				PushValue_Handle_ = (PUSHVALUE_FUNC)handle;
			} else if (func == "StartOption") {
				StartOption_Handle_ = (STARTOPTION_FUNC)handle;
			} else if (func == "StopOption") {
				StopOption_Handle_ = (STOPOPTION_FUNC)handle;
			} else if (func == "TestConnection") {
				TestConnection_Handle_ = (TESTCONNECTION_FUNC)handle;
			} else if (func == "DebugConnection") {
				DebugConnection_Handle_ = (DEBUGCONNECTION_FUNC)handle;
			} else if (func == "AdvanceRPC") {
				AdvanceRPC_Handle_ = (ADVANCERPC_FUNC)handle;
			}
		}

	} //namespace xboard
} // namespace xbrother

