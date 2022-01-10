#include <unordered_map>

#include "error_code.h"

const std::unordered_map<int, std::string> kErrorMessage = {
	{SUCCESS_X, "success"},
	{UNKNOW_ERROR, "unknown error"},
	{PARAMS_ERROR, "params error"},
	{FORMAT_ERROR, "formt error"},
	{MEMORY_FULL_ERROR, "memory is full"},
	{PROTOBUF_SERIAL_ERROR, "protobuf serialize error"},
	{APP_START_ERROR, "app is not started normally"},
	{AGENT_ERROR, "agent error"},
	{AGENT_BOARD_ERROR, "device not load or load failed"},
	{AGENT_CONTROL_ERROR, "control error"},
	{AGENT_UNAVAILABLE_ERROR, "agent function unavailable"},
	{AGENT_CROSS_COLLECT_ERROR, "different agent collect the same device"},
	{TRANSFER_CONNECT_ERROR, "transfer connect error"},
	{TRANSFER_SEND_ERROR, "transfer send error"},
	{TRANSFER_RECV_ERROR, "transfer recv error"},
	{TRANSFER_RECV_TIMEOUT, "transfer recv timeout"},
	{RESOURCE_GET_ERROR, "get info from cmdb error"},
	{ACTION_RECV_LEN_LESS, "unpack len less"},
	{ACTION_RECV_LEN_ERROR, "unpack len error"},
	{ACTION_CHECK_FIELD, "pack/unpack check failed"},
	{DATATRANSIT_CHAN_FULL_ERROR, "data channel is full"},
	{DATATRANSIT_RPC_FULL_ERROR, "rpc connnections is out of limit"},
	{QUEUE_FULL_ERROR, "queue is full"},
	{QUEUE_NOT_EXIST, "queue is not exist"},
	{DL_OPEN_ERROR, "dlopen error"},
	{DL_CLOSE_ERROR, "dlclose error"},
	{DL_SYM_ERROR, "dlsym error"},
	{DL_HANDLE_NULL, "dl handle is null"}
};


std::string getErrMsg(int err) {
	auto it = kErrorMessage.find(err);
	if (it == kErrorMessage.end()) {
		return "unknow error";
	}
	return it->second;
}

