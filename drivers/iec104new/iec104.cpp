#include <absl/strings/numbers.h>
#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>

#include <iostream>

#include "agent.h"
#include "agent_manager.cpp"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.cpp"
#include "board_manager.h"
#include "iec104_agent.h"
#include "iec104_board_manager.h"
#include "iec104_command_builder.h"
#include "pkg/util/log/log.h"
#include "spot_value_manager.h"
using namespace std;

#define IEC104_EXPORT __attribute__((visibility("default")))

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
IEC104_EXPORT int InitDrv(ISouthPlatform *pl) {
  // 这里注册了一个spot changed 的handler，每次spot map
  // 保存的信息变化，就会push到上层
  SpotValueManager::Instance().AddSpotChangedHandler(
      [pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
        if (pl != nullptr) {
          pl->PushValue(brdVal, spots);
        }
      });

  std::unordered_map<std::string, std::string> config;
  pl->GetCollectConfig(config);
  CollectConfig::Instance().ConfigSet(config);

  return 0;
}

// 释放驱动，在卸载动态库前调用一次
IEC104_EXPORT int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/
IEC104_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  Info("Add board:{}", boardInfo.resource_id);
  std::shared_ptr<Board> board;
  auto res = IEC104BoardManager::Instance().AddBoard(boardInfo, board);
  if (res < 0) return res;
  return AgentManager::Instance().AddBoard<Iec104Agent>(board);
}

IEC104_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  Info("Add board:{}", board_info.resource_id);
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  return 0;
}

IEC104_EXPORT int DeleteBoard(const std::string &board_id) {
  Info("del board:{}", board_id);
  IEC104BoardManager::Instance().DeleteBoard(board_id);
  return 0;
}

IEC104_EXPORT int UpdateTemplate(const std::string &board_type) {
  Info("UpdateTemplate:{}", board_type);
  IEC104BoardManager::Instance().UpdateTemplate(board_type);
  return 0;
}

IEC104_EXPORT int GetConfigUI(const std::string &protocol,
                              std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
IEC104_EXPORT int GetValue(const std::vector<std::string> &ids,
                           std::vector<SpotValue> &values) {
  SpotValueManager::Instance().GetValue(ids, values);
  return 0;
}

IEC104_EXPORT int GetMetrics(const std::string &id, BoardMetric &boardMetric,
                             std::vector<OrderMetric> &ordeMetric) {
  SpotValueManager::Instance().GetMetric(id, boardMetric, ordeMetric);
  return 0;
}

// 设置测点值,
// TODO:这里是同步接口
IEC104_EXPORT int Control(
    const std::string &board_id, const std::string &spot_id,
    const std::variant<int64_t, double, std::string> &value) {
  Info("{} called,board id: {} ,spot_id :{}", __FUNCTION__, board_id, spot_id);
  auto brd = IEC104BoardManager::Instance().GetBoard(board_id);
  if (brd == nullptr) return -1;
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(brd);
  if (iec104Board == nullptr) return -1;
  return iec104Board->controlValue(spot_id, value);
}

IEC104_EXPORT int StartBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = IEC104BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
      auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
      iec104Board->manager->startCollect();
    }
  }
  return 0;
}

IEC104_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = IEC104BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
      auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
      iec104Board->manager->stopCollect();
    }
    Info("board {} stops collecting ", board_id);
  }
  return 0;
}

/**************************************调试辅助接口********************************/
IEC104_EXPORT int TestConnection(const std::string &board_id,
                                 std::vector<int> &error_codes) {
  auto brd = IEC104BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) {
    error_codes.push_back(99);  //参数错误
    return 0;
  }

  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(brd);

  bool sts = iec104Board->testIedConnect();
  if (!sts) {
    error_codes.push_back(98);  //超时
    error_codes.push_back(16);  //发送失败
  } else {
    error_codes.push_back(0);  //收发成功
    error_codes.push_back(0);
  }
  return 0;
}

IEC104_EXPORT int AdvancedRPC(const std::string &board_id,
                              const std::string &url,
                              const std::string &params,
                              std::string &result) {
  auto board = IEC104BoardManager::Instance().GetBoard(board_id);
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(board);
  if (board == nullptr || iec104Board == nullptr) {
    return -1;
  }
  if (url == "debug/start") {
    board->SetDebug(params);
  } else if (url == "debug/stop") {
    board->SetDebug(params);
  } else if (url == "debug/info") {
    //前端页面会调用这个获取调试信息的接口，每次调用这个接口，要去检查设备是否处于调试状态，否则要开启调试。每次调用这个接口默认
    // board->GetDebugLog(params, result);
    iec104Board->getDebugInfo(params, result);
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

IEC104_EXPORT int InitAddBoard(const BoardInfo &boardInfo) {
  Info("init Add board:{}", boardInfo.resource_id);
  std::shared_ptr<Board> board;
  auto res = IEC104BoardManager::Instance().AddBoard(boardInfo, board);
  if (res < 0) return res;
  return AgentManager::Instance().InitAddBoard<Iec104Agent>(board);
}

IEC104_EXPORT int StartCollectAfterInit() {
  return AgentManager::Instance().StartCollectAfterInit();
}