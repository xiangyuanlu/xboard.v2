#include <unordered_map>

#ifdef CAKE_INCLUDE_ERROR_CODE
#include "error_code.h"
#else
#include "pkg/error/error_code.h"
#endif

const std::unordered_map<int, std::string> kErrorMessage = {{SUCCESS_X, "success"},
                                                            {UNKNOW_ERROR, "unknown error"},
                                                            {PARAMS_ERROR, "params error"},
                                                            {FORMAT_ERROR, "formt error"},
                                                            {MEMORY_FULL_ERROR, "memory is full"},
                                                            {PROTOBUF_SERIAL_ERROR, "protobuf serialize error"},
                                                            {PROTOBUF_PARSE_ERROR, "protobuf parse error"},
                                                            {APP_START_ERROR, "app is not started normally"},
                                                            {AGENT_ERROR, "agent error"},
                                                            {AGENT_BOARD_ERROR, "device not load or load failed"},
                                                            {AGENT_CONTROL_ERROR, "control error"},
                                                            {AGENT_UNAVAILABLE_ERROR, "agent function unavailable"},
                                                            {AGENT_CROSS_COLLECT_ERROR, "different agent collect the same device"},
                                                            {AGENT_CREATE_ERROR, "create agent error"},
                                                            {TRANSFER_CONNECT_ERROR, "transfer connect error"},
                                                            {TRANSFER_SEND_ERROR, "transfer send error"},
                                                            {TRANSFER_RECV_ERROR, "transfer recv error"},
                                                            {TRANSFER_RECV_TIMEOUT, "transfer recv timeout"},
                                                            {RESOURCE_GET_ERROR, "get info from cmdb error"},
                                                            {RESOURCE_EMPTY_ERROR, "resource info is empty"},
                                                            {ACTION_RECV_LEN_LESS, "unpack len less"},
                                                            {ACTION_RECV_LEN_ERROR, "unpack len error"},
                                                            {ACTION_CHECK_FIELD, "pack/unpack check failed"},
                                                            {DATATRANSIT_CHAN_FULL_ERROR, "data channel is full"},
                                                            {DATATRANSIT_RPC_FULL_ERROR, "rpc connnections is out of limit"},
                                                            {QUEUE_FULL_ERROR, "queue is full"},
                                                            {QUEUE_NOT_EXIST, "queue is not exist"},
                                                            {QUEUE_INIT_ERROR, "queue init error"},
                                                            {DL_OPEN_ERROR, "dlopen error"},
                                                            {DL_CLOSE_ERROR, "dlclose error"},
                                                            {DL_SYM_ERROR, "dlsym error"},
                                                            {DL_HANDLE_NULL, "dl handle is null"},
                                                            {API_BIND_ERROR, "api server bind error"},
                                                            {CMDB_INIT_ERROR, "cmdb init error"},
                                                            {PLUGIN_INIT_ERROR, "plugin init error"},
                                                            {CMDB_VISIT_ERROR, "cmdb visit error"},
                                                            {GRPC_BINDSTART_ERROR, "grpc bind and start error"},
                                                            {THREAD_CREATE_ERROR, "create thread error"},
                                                            {GRAPH_CIRCLE_ERROR, "graph has circle"},
                                                            {DB_INIT_ERROR, "db init error"},
                                                            {MDBX_OP_ERROR, "mdbx operate error"},
                                                            {DIR_CREATE_ERROR, "create directory error"},
                                                            {OPEN_DB_ERROR, "open db error"},
                                                            {WRITE_DB_ERROR, "write db error"},
                                                            {SCAN_DB_ERROR, "scan db error"},
                                                            {NORTH_CREATE_ERROR, "create north error"},
                                                            {NORTH_UPD_NO_TF_CARD_ERROR, "update north error, no TF card!"},
                                                            {NORTH_DEL_ERROR, "delete north error, can not find this north"},
                                                            {NORTH_ADD_ERROR, "add north error, this north already exists"},
                                                            {NORTH_REQUEST_ERROR, "north requst error, guid or id is empty"},
                                                            {NORTH_REFRESH_ERROR, "north refresh error, can not find this north"},
                                                            {NORTH_GET_STATUS_ERROR, "north get status error, can not find this north"},
                                                            {CONDITION_NOT_SATISFIED, "strategy condition is not satisfied"},
                                                            {CONDITION_WRONG_TYPE, "strategy condition type is not correct"},
                                                            {CONDITION_WRONG_TIME, "strategy condition time format is not correct"},
                                                            {CONDITION_DATA_NOT_READY, "strategy condition data is not ready"},
                                                            {CONDITION_DATA_ABNORMAL, "strategy condition data is abnormal"},
                                                            {STRATEGY_NAME_TOO_LONG, "strategy name is too long"},
                                                            {STRATEGY_CONTENT_TOO_LONG, "strategy content is too large"},
                                                            {SQLITE_EXEC_ERROR, "sqlite exec error"},
                                                            {SQLITE_OPEN_ERROR, "sqlite open error"}};

std::string getErrMsg(int err) {
  auto it = kErrorMessage.find(err);
  if (it == kErrorMessage.end()) {
    return "unknow error";
  }
  return it->second;
}
