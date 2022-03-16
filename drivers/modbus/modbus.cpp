#include <iostream>
#include <nlohmann/json.hpp>

#include "agent.h"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.h"
#include "log/log.h"
#include "modbus_agent_builder.h"
#include "modbus_command_builder.h"
#include "spot_value_manager.h"

using namespace std;

#define MODBUS_EXPORT __attribute__((visibility("default")))

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
MODBUS_EXPORT int InitDrv(ISouthPlatform *pl) {
  SpotValueManager::Instance().AddSpotChangedHandler([pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
    if (pl != nullptr) {
      pl->PushValue(brdVal, spots);
    }
  });
  BoardManager::Instance();
  AgentManager::Instance();
  shared_ptr<ModbusCommandBuilder> spot_command_builder = make_shared<ModbusCommandBuilder>();
  shared_ptr<ModbusAgentBuilder> agent_builder = make_shared<ModbusAgentBuilder>();
  BoardManager::Instance().SetSpotsCommandsBuilder(spot_command_builder);
  AgentManager::Instance().SetAgentBuilder(agent_builder);

  // SpotValueManager::Instance().
  return 0;
}

// 释放驱动，在卸载动态库前调用一次
MODBUS_EXPORT int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/
MODBUS_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  Infof("Add board:%s", boardInfo.resource_id.c_str());
  BoardManager::Instance().AddBoard(boardInfo);
  auto board = BoardManager::Instance().GetBoard(boardInfo.resource_id);
  if (boardInfo.is_collect) {
    board->status_.StartCollect();
  } else {
    board->status_.StopCollet();
  }
  SpotValue boardVal;
  boardVal.resource_id = boardInfo.resource_id;
  boardVal.status = XbrotherStatus::UnKown;
  boardVal.value = "";
  boardVal.timestamp = std::time(nullptr);
  std::vector<SpotValue> valList;
  SpotValueManager::Instance().AddValue(boardVal, valList);
  AgentManager::Instance().AddBoard(board);

  return 0;
}

MODBUS_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  Debugf("AddBoard");
  return 0;
}

MODBUS_EXPORT int DeleteBoard(const std::string &board_id) {
  BoardManager::Instance().DeleteBoard(board_id);
  AgentManager::Instance().DeleteBoard(board_id);
  return 0;
}

MODBUS_EXPORT int UpdateTemplate(const std::string &board_type) { return 0; }

MODBUS_EXPORT int GetConfigUI(const std::string &protocol, std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
MODBUS_EXPORT int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
  SpotValueManager::Instance().GetValue(ids, values);
  return 0;
}

// 设置测点值,
// TODO:这个写测点是个异步接口，同步接口没超时参数的传入
MODBUS_EXPORT int Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) return -1;

  return brd->Control(spot_id, value);
}

MODBUS_EXPORT int StartBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
    }
  }
  return 0;
}

MODBUS_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
    }
  }
  return 0;
}

/**************************************调试辅助接口********************************/
MODBUS_EXPORT int TestConnection(const std::string &board_id, std::vector<int> &error_codes) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) {
    error_codes.push_back(99);  //参数错误
  }
  int sts = brd->TestConnect();
  if (sts < 0) {
    error_codes.push_back(98);  //超时
  }
  sts &= 0xff;
  if (sts == CommandStatus::kStatusSendFail) {
    error_codes.push_back(sts);  //发送失败
  } else if (sts == CommandStatus::kStatusOK) {
    error_codes.push_back(0);  //收发成功
    error_codes.push_back(0);
  } else if (sts == CommandStatus::kStatusNoResponse || sts == CommandStatus::kStatusResponseErr) {
    error_codes.push_back(0);  //发送成功
    error_codes.push_back(sts);
  } else {
    error_codes.push_back(sts);
  }
  return 0;
}

MODBUS_EXPORT int AdvancedRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result) {
  auto board = BoardManager::Instance().GetBoard(board_id);
  if (board == nullptr) {
    return -1;
  }
  if (url == "debug/start") {
    board->SetDebug(params);
  } else if (url == "debug/stop") {
    board->SetDebug(params);
  } else if (url == "debug/info") {
    //前端页面只会调用这个获取调试信息的接口，每次调用这个接口，要去检查设备是否处于调试状态，否则要开启调试。每次调用这个接口默认
    board->GetDebugLog(params, result);
    //组成json数据包

  } else if (url == "capture/start") {
    result = board->StartTrace(params);
  } else if (url == "capture/stop") {
    result = board->StopTrace(params);
  } else if (url == "capture/status") {
    result = board->capture_.Status();
  } else if (url == "board/commands") {  //获取板卡的命令参数
    board->GetCommands(result);
  }
  return 0;
}
