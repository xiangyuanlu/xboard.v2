#include <iostream>

#include "agent.h"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.h"
#include "log/log.h"
#include "spot_value_manager.h"
#include "virtual_agent_builder.h"
#include "virtual_command_builder.h"
using namespace std;

#define SANTAK_EXPORT __attribute__((visibility("default")))

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
SANTAK_EXPORT int InitDrv(ISouthPlatform *pl) {
  SpotValueManager::Instance().AddSpotChangedHandler([pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
    if (pl != nullptr) {
      pl->PushValue(brdVal, spots);
    }
  });
  BoardManager::Instance();
  AgentManager::Instance();
  shared_ptr<VirtualCommandBuilder> spot_command_builder = std::make_shared<VirtualCommandBuilder>();
  shared_ptr<VirtualAgentBuilder> agent_builder = std::make_shared<VirtualAgentBuilder>();
  BoardManager::Instance().SetSpotsCommandsBuilder(spot_command_builder);
  AgentManager::Instance().SetAgentBuilder(agent_builder);
  return 0;
}

// 释放驱动，在卸载动态库前调用一次
SANTAK_EXPORT int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/
SANTAK_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  BoardManager::Instance().AddBoard(boardInfo);
  auto board = BoardManager::Instance().GetBoard(boardInfo.resource_id);

  AgentManager::Instance().AddBoard(board);

  return 0;
}

SANTAK_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  Debugf("AddBoard");
  return 0;
}

SANTAK_EXPORT int DeleteBoard(const std::string &board_id) {
  BoardManager::Instance().DeleteBoard(board_id);
  AgentManager::Instance().DeleteBoard(board_id);
  return 0;
}

SANTAK_EXPORT int UpdateTemplate(const std::string &board_type) {
  BoardManager::Instance().UpdateTemplate(board_type);
  return 0;
}

SANTAK_EXPORT int GetConfigUI(const std::string &protocol, std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
SANTAK_EXPORT int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
  SpotValueManager::Instance().GetValue(ids, values);
  return 0;
}

// 设置测点值,
// TODO:这个写测点是个异步接口，同步接口没超时参数的传入
SANTAK_EXPORT int Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) return -1;

  return brd->Control(spot_id, value);
}

SANTAK_EXPORT int StartBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
      board->virtualEnable = true;
    }
  }
  return 0;
}

SANTAK_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
      board->virtualEnable = false;
    }
  }
  return 0;
}

/**************************************调试辅助接口********************************/
SANTAK_EXPORT int TestConnection(const std::string &board_id, std::vector<int> &error_codes) { return 0; }

SANTAK_EXPORT int AdvancedRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result) {
  auto board = BoardManager::Instance().GetBoard(board_id);
  if (board == nullptr) {
    return -1;
  }
  if (url == "debug/start") {
    board->SetDebug(params);
  } else if (url == "debug/stop") {
    board->SetDebug(params);
  } else if (url == "debug/info") {
    std::list<std::shared_ptr<CommandLog>> logs;
    board->GetDebugLog(params, result);
  } else if (url == "capture/start") {
    result = board->StartTrace(params);
  } else if (url == "capture/stop") {
    result = board->StopTrace(params);
  } else if (url == "capture/status") {
    result = board->capture_.Status();
  } else if (url == "set_error") {
    board->setStatu(params, result);
  } else if (url == "get_range") {
    board->getRange(result);
  } else if (url == "set_range") {
    board->setRange(params, result);
  } else if (url == "reset_spot") {
    board->resetRange(params, result);
  } else if (url == "board/commands") {  //获取板卡的命令参数
    board->GetCommands(result);
  }

  return 0;
}
