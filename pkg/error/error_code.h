
#include <string>
#include <unordered_map>

#ifndef LIB_ERROR_CODE_H
#define LIB_ERROR_CODE_H

//成功
#define SUCCESS_X 0

//公共
#define UNKNOW_ERROR 1
#define PARAMS_ERROR 2
#define NOT_EXIST_ERROR 3

#define REGISTERED_ERROR 10
#define CALL_API_ERROR 11
#define IS_EXIST_ERROR 12
#define MEMORY_FULL_ERROR 13
#define PROTOBUF_SERIAL_ERROR 14

// xboard  100-199
#define XBOARD_AGENT_ERROR 101

// agent 200-299
#define AGENT_ERROR 200
#define AGENT_BOARD_ERROR 201
#define AGENT_CONTROL_ERROR 202
#define AGENT_UNAVAILABLE_ERROR 203

// transfer 300-399
#define TRANSFER_CONNECT_ERROR 300
#define TRANSFER_SEND_ERROR 301
#define TRANSFER_RECV_ERROR 302
#define TRANSFER_RECV_TIMEOUT 303

// parser 400-499
#define P_FUNC_NOT_EXIST 400
#define P_FUNC_DATA_ERROR 401
#define P_FUNC_DATA_LEN 402
#define P_FUNC_PARAM_ERROR 403

// publisher 500-599

// protocol template 600-699

// resource 700-799
#define RESOURCE_GET_ERROR 700

// actions 800-899
#define ACTION_ERROR 800
#define ACTION_RECV_LEN_ERROR 801
#define ACTION_RECV_LEN_LESS 802
#define ACTION_PARAMS_ERROR 803
#define ACTION_CHECK_FIELD 804
#define ACTION_UPDATE_FIELD 805
#define ACTION_VALIDATE_FIELD 806
#define ACTION_PACK_EMPTY 807
#define ACTION_NODE_EMPTY 808

// binary driver 900-999
#define BINARY_PACKET_VALUE_EMPTY 901
#define BINARY_FIELD_VALUE_EMPTY 902

// equipment board 1000-1099
#define EQUIPMENT_COLLECT_ERROR 1000
#define EQUIPMENT_COLLECT_CMD_ERROR 1001

// data transit 1100-1199
#define DATATRANSIT_CHAN_FULL_ERROR 1100
#define DATATRANSIT_RPC_FULL_ERROR 1101

//queue 1200-1299
#define QUEUE_FULL_ERROR 1200
#define QUEUE_NOT_EXIST 1201

const std::unordered_map<int, std::string> kErrorMessage = {
	{SUCCESS_X, "success"},
	{UNKNOW_ERROR, "unknown error"},
	{PARAMS_ERROR, "params error"},
	{MEMORY_FULL_ERROR, "memory is full"},
	{PROTOBUF_SERIAL_ERROR, "protobuf serialize error"},
	{AGENT_ERROR, "agent error"},
	{AGENT_BOARD_ERROR, "device not load or load failed"},
	{AGENT_CONTROL_ERROR, "control error"},
	{AGENT_UNAVAILABLE_ERROR, "agent function unavailable"},
	{TRANSFER_CONNECT_ERROR, "transfer connect error"},
	{TRANSFER_SEND_ERROR, "transfer send error"},
	{TRANSFER_RECV_ERROR, "transfer recv error"},
	{TRANSFER_RECV_TIMEOUT, "transfer recv timeout"},
	{RESOURCE_GET_ERROR, "get info from cmdb error"},
	{ACTION_RECV_LEN_LESS, "unpack len less"},
	{ACTION_RECV_LEN_ERROR, "unpack len error"},
	{ACTION_CHECK_FIELD, "pack/unpack check failed"},
	{DATATRANSIT_CHAN_FULL_ERROR, "data channel is full"},
<<<<<<< Updated upstream
	{DATATRANSIT_RPC_FULL_ERROR, "rpc connnections is out of limit"},
	{QUEUE_FULL_ERROR, "queue is full"},
	{QUEUE_NOT_EXIST, "queue is not exist"}
};
=======
	{DATATRANSIT_RPC_FULL_ERROR, "rpc connnections is out of limit"}};
>>>>>>> Stashed changes

static std::string getErrMsg(int err)
{
	auto it = kErrorMessage.find(err);
	if (it == kErrorMessage.end())
	{
		return "unknow error";
	}
	return it->second;
}

#endif // LIB_ERROR_CODE_H
