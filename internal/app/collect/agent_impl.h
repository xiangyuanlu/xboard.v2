#pragma once

#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"

namespace xbrother {
	namespace xboard {

		//Agent接口函数定义
		typedef int (*INITDRV_FUNC)(IPlatform *);
		typedef int (*FREEDRV_FUNC)();
		typedef int (*ADDBOARD_FUNC)(const BoardInfo &);
		typedef int (*UPDATEBOARD_FUNC)(const BoardInfo &);
		typedef int (*DELETEBOARD_FUNC)(const std::string &);
		typedef int (*UPDATETEMPLATE_FUNC)(const std::string &);
		typedef int (*GETCONFIGUI_FUNC)(const std::string &, std::string &);
		typedef int (*GETVALUE_FUNC)(const std::vector<std::string> &, std::vector<SpotValue> &);
		typedef int (*CONTROL_FUNC)(const std::string &, const std::string &, const std::variant<int64_t, double, std::string> &);
		//typedef int (*SETALARM_FUNC)(const std::string &);
		typedef int (*STARTBOARDCOLLECT_FUNC)(const std::vector<std::string> &);
		typedef int (*STOPBOARDCOLLECT_FUNC)(const std::vector<std::string> &);
		typedef int (*TESTCONNECTION_FUNC)(const std::string &, std::vector<int> &);
		typedef int (*DEBUGCONNECTION_FUNC)(const std::string &, const std::string &, std::string &);
		typedef int (*ADVANCERPC_FUNC)(const std::string &, const std::string &, const std::string &, std::string &);
		//typedef int (*SETRESOURCE_FUNC)(const std::string &);

		static const std::vector<std::string> AgentFuncs = {"InitDrv", "FreeDrv", "AddBoard",
			"UpdateBoard", "DeleteBoard", "UpdateTemplate", "GetConfigUI", "GetValue", "Control",
			"StartBoardCollect", "StopBoardCollect", "TestConnection", "DebugConnection", "AdvanceRPC"};

		//采集代理，将pkg/boarddef/agent.h二次封装
		//--Agent接口不会经常变更
		//--Agent有高级接口可应对后续接口扩充
		//--Agent接口一旦变更，除了Agent实现要改，平台也要跟着改
		//--结论：逆天设计，为了重构而重构，共济不断做证明题的文化，你懂的！
		class Agent {
			public:
				Agent();
				~Agent();

			public:
				int InitDrv(IPlatform *pl);
				int FreeDrv();
				int AddBoard(const BoardInfo &boardInfo);
				int UpdateBoard(const BoardInfo &boardInfo);
				int DeleteBoard(const std::string &board_id);
				int UpdateTemplate(const std::string &board_type);
				int GetConfigUI(const std::string &protocol, std::string &params);
				int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values);
				int Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value);
				int StartBoardCollect(const std::vector<std::string> &board_ids);
				int StopBoardCollect(const std::vector<std::string> &board_ids);
				int TestConnection(const std::string &board_id, std::vector<int> &error_codes);
				int DebugConnection(const std::string &board_id, const std::string &debug_id, std::string &logs);
				int AdvanceRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result);

			public:
				void SetFunc(const std::string &func, void * handle);

			private:
				INITDRV_FUNC InitDrv_Handle_;
				FREEDRV_FUNC FreeDrv_Handle_;
				ADDBOARD_FUNC AddBoard_Handle_;
				UPDATEBOARD_FUNC UpdateBoard_Handle_;
				DELETEBOARD_FUNC DeleteBoard_Handle_;
				UPDATETEMPLATE_FUNC UpdateTemplate_Handle_;
				GETCONFIGUI_FUNC GetConfigUI_Handle_;
				GETVALUE_FUNC GetValue_Handle_;
				CONTROL_FUNC Control_Handle_;
				STARTBOARDCOLLECT_FUNC StartBoardCollect_Handle_;
				STOPBOARDCOLLECT_FUNC StopBoardCollect_Handle_;
				TESTCONNECTION_FUNC TestConnection_Handle_;
				DEBUGCONNECTION_FUNC DebugConnection_Handle_;
				ADVANCERPC_FUNC AdvanceRPC_Handle_;
		};

	} //namespace xboard
} // namespace xbrother

