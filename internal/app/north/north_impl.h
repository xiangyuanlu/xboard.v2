#pragma once

#include "pkg/boarddef/board_info.h"
#include "internal/pkg/platform/platform.h"

#include "internal/pkg/proto/north/north.pb.h"

using internal::pkg::proto::north::XnorthOption;

namespace xbrother {
	namespace xboard {

		//北向代理接口函数定义
		typedef int (*INITNORTH_FUNC)(INorthPlatform *);
		typedef int (*FREENORTH_FUNC)();
		typedef int (*UPDATEOPTION_FUNC)(const XnorthOption &);
		typedef int (*DELETEOPTION_FUNC)(const XnorthOption &);
		typedef int (*STARTOPTION_FUNC)(const XnorthOption &);
		typedef int (*STOPOPTION_FUNC)(const XnorthOption &);
		typedef int (*UPDATETEMPLATENORTH_FUNC)();
		typedef int (*GETCONFIGUINORTH_FUNC)(const std::string &, std::string &);
		typedef int (*TESTCONNECTIONNORTH_FUNC)(const XnorthOption &, std::vector<int> &);
		typedef int (*DEBUGCONNECTIONNORTH_FUNC)(const XnorthOption &, std::string &);
		typedef int (*ADVANCERPCNORTH_FUNC)(const XnorthOption &, const std::string &, const std::string &, std::string &);
        typedef int (*GETOPTIONSTATUS_FUNC)(const XnorthOption &, std::string &);
        typedef int (*REFRESHOPTION_FUNC)(const XnorthOption &);

		static const std::vector<std::string> NorthFuncs = {"InitNorth", "FreeNorth", "UpdateOption",
			"DeleteOption", "StartOption", "StopOption", "UpdateTemplateNorth", "GetConfigUINorth",
			"TestConnectionNorth", "DebugConnectionNorth", "AdvanceRPCNorth", "GetOptionStatus", "RefreshOption"};

		//北向代理，将internal/pkg/north/north.h二次封装，同Agent设计
		class Northor {
			public:
				Northor();
				~Northor();

			public:
				int InitNorth(INorthPlatform * pl);
				int FreeNorth();
				int UpdateOption(const XnorthOption &option);
				int DeleteOption(const XnorthOption &option);
				int StartOption(const XnorthOption &option);
				int StopOption(const XnorthOption &option);
				int UpdateTemplateNorth();
				int GetConfigUINorth(const std::string &protocol, std::string &params);
				int TestConnectionNorth(const XnorthOption &option, std::vector<int> &error_codes);
				int DebugConnectionNorth(const XnorthOption &option, std::string &logs);
				int AdvanceRPCNorth(const XnorthOption &option, const std::string &url, const std::string &params, std::string &result);
                int GetOptionStatus(const XnorthOption &option, std::string &status);
                int RefreshOption(const XnorthOption &option);

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITNORTH_FUNC InitNorth_Handle_;
				FREENORTH_FUNC FreeNorth_Handle_;
				UPDATEOPTION_FUNC UpdateOption_Handle_;
				DELETEOPTION_FUNC DeleteOption_Handle_;
				STARTOPTION_FUNC StartOption_Handle_;
				STOPOPTION_FUNC StopOption_Handle_;
				UPDATETEMPLATENORTH_FUNC UpdateTemplateNorth_Handle_;
				GETCONFIGUINORTH_FUNC GetConfigUINorth_Handle_;
				TESTCONNECTIONNORTH_FUNC TestConnectionNorth_Handle_;
				DEBUGCONNECTIONNORTH_FUNC DebugConnectionNorth_Handle_;
				ADVANCERPCNORTH_FUNC AdvanceRPCNorth_Handle_;
                GETOPTIONSTATUS_FUNC GetOptionStatus_Handle_;
                REFRESHOPTION_FUNC RefreshOption_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

