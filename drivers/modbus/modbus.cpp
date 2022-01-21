#include <iostream>

#include "agent.h"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.h"
#include "log/log.h"
#include "modbus_agent_builder.h"
#include "modbus_spots_commands_builder.h"

using namespace std;

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
int InitDrv(IPlatform *pl) {
  BoardManager::Instance();
  AgentManager::Instance();
  shared_ptr<ModbusSpotsCommands> spot_command_builder =
      make_shared<ModbusSpotsCommands>();
  shared_ptr<ModbusAgentBuilder> agent_builder =
      make_shared<ModbusAgentBuilder>();
  BoardManager::Instance().SetSpotsCommandsBuilder(spot_command_builder);
  AgentManager::Instance().SetAgentBuilder(agent_builder);
  return 0;
}

// 释放驱动，在卸载动态库前调用一次
int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/

int AddBoard(const BoardInfo &boardInfo) {
  BoardManager::Instance().AddBoard(boardInfo);
  auto board = BoardManager::Instance().GetBoard(boardInfo.resource_id);

  AgentManager::Instance().AddBoard(board);

  return 0;
}

int UpdateBoard(const BoardInfo &board_info) {
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  Debugf("AddBoard");
  return 0;
}

int DeleteBoard(const std::string &board_id) {
  BoardManager::Instance().DeleteBoard(board_id);
  AgentManager::Instance().DeleteBoard(board_id);
  return 0;
}

int UpdateTemplate(const std::string &board_type) { return 0; }

int GetConfigUI(const std::string &protocol, std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
int GetValue(const std::vector<std::string> &ids,
             std::vector<SpotValue> &values) {
  std::vector<std::shared_ptr<Board>> boards;
  BoardManager::Instance().GetAllBoard(boards);

  for (auto &spot_id : ids) {
    for (auto &board : boards) {
      for (auto &spot : board->read_spots_) {
        if (spot->resource_id == spot_id) {
          values.push_back(spot->spot_value_);
        }
      }
      for (auto &spot : board->write_spots_) {
        if (spot->resource_id == spot_id) {
          values.push_back(spot->spot_value_);
        }
      }
    }
  }

  return 0;
}

// 设置测点值
int Control(const std::string &board_id, const std::string &spot_id,
            const std::variant<int64_t, double, std::string> &value) {
  return 0;
}

// 告警设置，对于下层支持告警的确认，受理才需要此接口,GUID\确认或受理，平台定义通用json格式
// int SetAlarm(std::string json) TODO

int StartCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->board_info_->is_collect = true;
    }
  }
  return 0;
}

int StopCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->board_info_->is_collect = false;
    }
  }
  return 0;
}

/**************************************调试辅助接口********************************/
int TestConnection(const std::string &board_id, std::vector<int> &error_codes) {
  return 0;
}

// 一组接口实现
int DebugConnection(const std::string &board_id, const std::string &debug_id,
                    std::string &logs) {
  return 0;
}

// int GetProtocol(std::vector<std::string>& protocols);

int AdvancedRPC(const std::string &board_id, const std::string &url,
                const std::string &params, std::string &result) {
  return 0;
}
