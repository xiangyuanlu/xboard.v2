#include "internal/app/collect/agent_impl.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

        Agent::Agent()
            : InitDrv_Handle_(nullptr),
              FreeDrv_Handle_(nullptr),
              AddBoard_Handle_(nullptr),
              UpdateBoard_Handle_(nullptr),
              DeleteBoard_Handle_(nullptr),
              UpdateTemplate_Handle_(nullptr),
              GetConfigUI_Handle_(nullptr),
              GetValue_Handle_(nullptr),
              Control_Handle_(nullptr),
              StartBoardCollect_Handle_(nullptr),
              StopBoardCollect_Handle_(nullptr),
              TestConnection_Handle_(nullptr),
              DebugConnection_Handle_(nullptr),
              AdvancedRPC_Handle_(nullptr),
              InitAddBoard_Handle_(nullptr),
              StartCollectAfterInit_Handle_(nullptr),
              GetMetrics_Handle_(nullptr) {}

        Agent::~Agent() {}

        int Agent::InitDrv(ISouthPlatform *pl) {
          if (!InitDrv_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return InitDrv_Handle_(pl);
        }

        int Agent::FreeDrv() {
          if (!FreeDrv_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return FreeDrv_Handle_();
        }

        int Agent::AddBoard(const BoardInfo &boardInfo) {
          if (!AddBoard_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return AddBoard_Handle_(boardInfo);
        }

        int Agent::UpdateBoard(const BoardInfo &boardInfo) {
          if (!UpdateBoard_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return UpdateBoard_Handle_(boardInfo);
        }

        int Agent::DeleteBoard(const std::string &board_id) {
          if (!DeleteBoard_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return DeleteBoard_Handle_(board_id);
        }

        int Agent::UpdateTemplate(const std::string &board_type) {
          if (!UpdateTemplate_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return UpdateTemplate_Handle_(board_type);
        }

        int Agent::GetConfigUI(const std::string &protocol,
                               std::string &params) {
          if (!GetConfigUI_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return GetConfigUI_Handle_(protocol, params);
        }

        int Agent::GetValue(const std::vector<std::string> &ids,
                            std::vector<SpotValue> &values) {
          if (!GetValue_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return GetValue_Handle_(ids, values);
        }

        int Agent::Control(const std::string &board_id,
                           const std::string &spot_id,
                           const std::string &value) {
          if (!Control_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return Control_Handle_(board_id, spot_id, value);
        }

        int Agent::StartBoardCollect(
            const std::vector<std::string> &board_ids) {
          if (!StartBoardCollect_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return StartBoardCollect_Handle_(board_ids);
        }

        int Agent::GetMetrics(const std::string &id, BoardMetric &boardMetric,
                              std::vector<OrderMetric> &ordeMetric) {
          if (!GetMetrics_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return GetMetrics_Handle_(id, boardMetric, ordeMetric);
        }

        int Agent::StopBoardCollect(const std::vector<std::string> &board_ids) {
          if (!StopBoardCollect_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return StopBoardCollect_Handle_(board_ids);
        }

        int Agent::TestConnection(const std::string &board_id,
                                  std::vector<int> &error_codes) {
          if (!TestConnection_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return TestConnection_Handle_(board_id, error_codes);
        }

        int Agent::DebugConnection(const std::string &board_id,
                                   const std::string &debug_id,
                                   std::string &logs) {
          if (!DebugConnection_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return DebugConnection_Handle_(board_id, debug_id, logs);
        }

        int Agent::AdvancedRPC(const std::string &board_id,
                               const std::string &url,
                               const std::string &params, std::string &result) {
          if (!AdvancedRPC_Handle_) {
            return NOT_EXIST_ERROR;
          }

          return AdvancedRPC_Handle_(board_id, url, params, result);
        }

        void Agent::SetFunc(const std::string &func, void *handle) {
          if (func == "InitDrv") {
            InitDrv_Handle_ = (INITDRV_FUNC)handle;
          } else if (func == "FreeDrv") {
            FreeDrv_Handle_ = (FREEDRV_FUNC)handle;
          } else if (func == "AddBoard") {
            AddBoard_Handle_ = (ADDBOARD_FUNC)handle;
          } else if (func == "UpdateBoard") {
            UpdateBoard_Handle_ = (UPDATEBOARD_FUNC)handle;
          } else if (func == "DeleteBoard") {
            DeleteBoard_Handle_ = (DELETEBOARD_FUNC)handle;
          } else if (func == "UpdateTemplate") {
            UpdateTemplate_Handle_ = (UPDATETEMPLATE_FUNC)handle;
          } else if (func == "GetConfigUI") {
            GetConfigUI_Handle_ = (GETCONFIGUI_FUNC)handle;
          } else if (func == "GetValue") {
            GetValue_Handle_ = (GETVALUE_FUNC)handle;
          } else if (func == "Control") {
            Control_Handle_ = (CONTROL_FUNC)handle;
          } else if (func == "StartBoardCollect") {
            StartBoardCollect_Handle_ = (STARTBOARDCOLLECT_FUNC)handle;
          } else if (func == "StopBoardCollect") {
            StopBoardCollect_Handle_ = (STOPBOARDCOLLECT_FUNC)handle;
          } else if (func == "TestConnection") {
            TestConnection_Handle_ = (TESTCONNECTION_FUNC)handle;
          } else if (func == "DebugConnection") {
            DebugConnection_Handle_ = (DEBUGCONNECTION_FUNC)handle;
          } else if (func == "AdvancedRPC") {
            AdvancedRPC_Handle_ = (ADVANCEDRPC_FUNC)handle;
          } else if (func == "InitAddBoard") {
            InitAddBoard_Handle_ = (INITADDBOARD_FUNC)handle;
          } else if (func == "StartCollectAfterInit") {
            StartCollectAfterInit_Handle_ = (STARTCOLLECTBOARD_FUNC)handle;
          } else if (func == "GetMetrics") {
            GetMetrics_Handle_ = (GETMETRICS_FUNC)handle;
          }
        }

                int Agent::InitAddBoard(const BoardInfo &boardInfo) {
                  if (!InitAddBoard_Handle_) {
                    return NOT_EXIST_ERROR;
                  }

                  return InitAddBoard_Handle_(boardInfo);
                }

                int Agent::StartCollectAfterInit() {
                  if (!StartCollectAfterInit_Handle_) {
                    return NOT_EXIST_ERROR;
                  }

                  return StartCollectAfterInit_Handle_();
                }

                }  // namespace xboard
} // namespace xbrother

