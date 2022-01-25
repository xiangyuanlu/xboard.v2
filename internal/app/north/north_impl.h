#pragma once

#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"

#include "internal/pkg/proto/north/north.pb.h"

using internal::pkg::proto::north::XnorthOption;

namespace xbrother {
	namespace xboard {

		//北向代理接口函数定义
		typedef int (*INITNORTH_FUNC)(INorthPlatform *);
		typedef int (*FREENORTH_FUNC)();
		typedef int (*ADDOPTION_FUNC)(const XnorthOption &);
		typedef int (*UPDATEOPTION_FUNC)(const XnorthOption &);
		typedef int (*DELETEOPTION_FUNC)(const XnorthOption &);
		typedef int (*UPDATETEMPLATE_FUNC)();
		typedef int (*GETCONFIGUI_FUNC)(const std::string &, std::string &);
		typedef int (*PUSHVALUE_FUNC)(const SpotValue &, const std::vector<SpotValue> &);
		typedef int (*STARTOPTION_FUNC)(const XnorthOption &);
		typedef int (*STOPOPTION_FUNC)(const XnorthOption &);
		typedef int (*TESTCONNECTION_FUNC)(const XnorthOption &, std::vector<int> &);
		typedef int (*DEBUGCONNECTION_FUNC)(const XnorthOption &, std::string &);
		typedef int (*ADVANCERPC_FUNC)(const XnorthOption &, const std::string &, const std::string &, std::string &);

		static const std::vector<std::string> NorthFuncs = {"InitNorth", "FreeNorth", "AddOption",
			"UpdateOption", "DeleteOption", "UpdateTemplate", "GetConfigUI", "PushValue",
			"StartOption", "StopOption", "TestConnection", "DebugConnection", "AdvanceRPC"};

		//北向代理，将internal/pkg/north/north.h二次封装，同Agent设计
		class North {
			public:
				North();
				~North();

			public:
				int InitNorth(INorthPlatform * pl);
				int FreeNorth();
				int AddOption(const XnorthOption &option);
				int UpdateOption(const XnorthOption &option);
				int DeleteOption(const XnorthOption &option);
				int UpdateTemplate();
				int GetConfigUI(const std::string &protocol, std::string &params);
				int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotValue);
				int StartOption(const XnorthOption &option);
				int StopOption(const XnorthOption &option);
				int TestConnection(const XnorthOption &option, std::vector<int> &error_codes);
				int DebugConnection(const XnorthOption &option, std::string &logs);
				int AdvanceRPC(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result);

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITNORTH_FUNC InitNorth_Handle_;
				FREENORTH_FUNC FreeNorth_Handle_;
				ADDOPTION_FUNC AddOption_Handle_;
				UPDATEOPTION_FUNC UpdateOption_Handle_;
				DELETEOPTION_FUNC DeleteOption_Handle_;
				UPDATETEMPLATE_FUNC UpdateTemplate_Handle_;
				GETCONFIGUI_FUNC GetConfigUI_Handle_;
				PUSHVALUE_FUNC PushValue_Handle_;
				STARTOPTION_FUNC StartOption_Handle_;
				STOPOPTION_FUNC StopOption_Handle_;
				TESTCONNECTION_FUNC TestConnection_Handle_;
				DEBUGCONNECTION_FUNC DebugConnection_Handle_;
				ADVANCERPC_FUNC AdvanceRPC_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

