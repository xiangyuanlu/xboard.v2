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
		typedef int (*UPDATETEMPLATENORTH_FUNC)();
		typedef int (*GETCONFIGUINORTH_FUNC)(const std::string &, std::string &);
		typedef int (*PUSHVALUE_FUNC)(const SpotValue &, const std::vector<SpotValue> &);
		typedef int (*STARTOPTION_FUNC)(const XnorthOption &);
		typedef int (*STOPOPTION_FUNC)(const XnorthOption &);
		typedef bool (*ISBREAKRESUME_FUNC)();
		typedef int (*TESTCONNECTIONNORTH_FUNC)(const XnorthOption &, std::vector<int> &);
		typedef int (*DEBUGCONNECTIONNORTH_FUNC)(const XnorthOption &, std::string &);
		typedef int (*ADVANCERPCNORTH_FUNC)(const XnorthOption &, const std::string &, const std::string &, std::string &);

		static const std::vector<std::string> NorthFuncs = {"InitNorth", "FreeNorth", "AddOption", "UpdateOption",
			"DeleteOption", "UpdateTemplateNorth", "GetConfigUINorth", "PushValue", "StartOption", "StopOption",
			"IsBreakResume", "TestConnectionNorth", "DebugConnectionNorth", "AdvanceRPCNorth"};

		//北向代理，将internal/pkg/north/north.h二次封装，同Agent设计
		class Northor {
			public:
				Northor();
				~Northor();

			public:
				int InitNorth(INorthPlatform * pl);
				int FreeNorth();
				int AddOption(const XnorthOption &option);
				int UpdateOption(const XnorthOption &option);
				int DeleteOption(const XnorthOption &option);
				int UpdateTemplateNorth();
				int GetConfigUINorth(const std::string &protocol, std::string &params);
				int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotValue);
				int StartOption(const XnorthOption &option);
				int StopOption(const XnorthOption &option);
				bool IsBreakResume();
				int TestConnectionNorth(const XnorthOption &option, std::vector<int> &error_codes);
				int DebugConnectionNorth(const XnorthOption &option, std::string &logs);
				int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result);

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITNORTH_FUNC InitNorth_Handle_;
				FREENORTH_FUNC FreeNorth_Handle_;
				ADDOPTION_FUNC AddOption_Handle_;
				UPDATEOPTION_FUNC UpdateOption_Handle_;
				DELETEOPTION_FUNC DeleteOption_Handle_;
				UPDATETEMPLATENORTH_FUNC UpdateTemplateNorth_Handle_;
				GETCONFIGUINORTH_FUNC GetConfigUINorth_Handle_;
				PUSHVALUE_FUNC PushValue_Handle_;
				STARTOPTION_FUNC StartOption_Handle_;
				STOPOPTION_FUNC StopOption_Handle_;
				ISBREAKRESUME_FUNC IsBreakResume_Handle_;
				TESTCONNECTIONNORTH_FUNC TestConnectionNorth_Handle_;
				DEBUGCONNECTIONNORTH_FUNC DebugConnectionNorth_Handle_;
				ADVANCERPCNORTH_FUNC AdvanceRPCNorth_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

