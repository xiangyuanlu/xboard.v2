#pragma once

#include <variant>

#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"

namespace xbrother {
	namespace xboard {

		//Agent接口函数定义
		typedef int (*INITDRV_FUNC)(ISouthPlatform *);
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
		typedef int (*ADVANCEDRPC_FUNC)(const std::string &, const std::string &, const std::string &, std::string &);
                typedef int (*INITADDBOARD_FUNC)(const BoardInfo &);
                typedef int (*STARTCOLLECTBOARD_FUNC)();
                typedef int (*GETMETRICS_FUNC)(const std::string &,
                                               BoardMetric &,
                                               std::vector<OrderMetric> &);
                // typedef int (*SETRESOURCE_FUNC)(const std::string &);

                static const std::vector<std::string> AgentFuncs = {
                    "InitDrv",          "FreeDrv",
                    "AddBoard",         "UpdateBoard",
                    "DeleteBoard",      "UpdateTemplate",
                    "GetConfigUI",      "GetValue",
                    "Control",          "StartBoardCollect",
                    "StopBoardCollect", "TestConnection",
                    "DebugConnection",  "AdvancedRPC",
                    "InitAddBoard",     "StartCollectAfterInit",
                    "GetMetrics"};

                //采集代理，将pkg/boarddef/agent.h二次封装
                class Agent {
                 public:
                  Agent();
                  ~Agent();

                 public:
                  int InitDrv(ISouthPlatform *pl);
                  int FreeDrv();
                  int AddBoard(const BoardInfo &boardInfo);
                  int UpdateBoard(const BoardInfo &boardInfo);
                  int DeleteBoard(const std::string &board_id);
                  int UpdateTemplate(const std::string &board_type);
                  int GetConfigUI(const std::string &protocol,
                                  std::string &params);
                  int GetValue(const std::vector<std::string> &ids,
                               std::vector<SpotValue> &values);
                  int Control(const std::string &board_id,
                              const std::string &spot_id,
                              const std::string &value);
                  int StartBoardCollect(
                      const std::vector<std::string> &board_ids);
                  int StopBoardCollect(
                      const std::vector<std::string> &board_ids);
                  int TestConnection(const std::string &board_id,
                                     std::vector<int> &error_codes);
                  int DebugConnection(const std::string &board_id,
                                      const std::string &debug_id,
                                      std::string &logs);
                  int AdvancedRPC(const std::string &board_id,
                                  const std::string &url,
                                  const std::string &params,
                                  std::string &result);
                  int InitAddBoard(const BoardInfo &boardInfo);
                  int StartCollectAfterInit();
                  int GetMetrics(const std::string &id,
                                 BoardMetric &boardMetric,
                                 std::vector<OrderMetric> &ordeMetric);

                 public:
                  void SetFunc(const std::string &func, void *handle);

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
                  STARTBOARDCOLLECT_FUNC
                  StartBoardCollect_Handle_;
                  STOPBOARDCOLLECT_FUNC
                  StopBoardCollect_Handle_;
                  TESTCONNECTION_FUNC TestConnection_Handle_;
                  DEBUGCONNECTION_FUNC DebugConnection_Handle_;
                  ADVANCEDRPC_FUNC AdvancedRPC_Handle_;
                  INITADDBOARD_FUNC InitAddBoard_Handle_;
                  STARTCOLLECTBOARD_FUNC StartCollectAfterInit_Handle_;
                  GETMETRICS_FUNC GetMetrics_Handle_;
                };

                }  // namespace xboard
} // namespace xbrother

