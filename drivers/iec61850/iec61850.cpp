#include <absl/strings/numbers.h>
#include <absl/strings/str_replace.h>
#include <absl/strings/str_split.h>

#include <iostream>

#include "agent.h"
#include "agent_manager.h"
#include "blob_info.h"
#include "board.h"
// #include "board_builder.h"
#include "iec61850_agent.h"
#include "iec61850_blob_manager.h"
#include "iec61850_board.h"
#include "iec61850_board_builder.h"
#include "iec61850_board_manager.h"
#include "iec61850_command_builder.h"
//
#include "agent_manager.cpp"
#include "pkg/util/log/log.h"
#include "protocol/iec61850_command.h"
#include "spot_value_manager.h"
using namespace std;

#define IEC61850_EXPORT __attribute__((visibility("default")))

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
IEC61850_EXPORT int InitDrv(ISouthPlatform *pl) {
  // 这里注册了一个spot changed 的handler，每次spot map
  // 保存的信息变化，就会push到上层
  SpotValueManager::Instance().AddSpotChangedHandler(
      [pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
        if (pl != nullptr) {
          pl->PushValue(brdVal, spots);
        }
      });

  if (pl != nullptr) {
    IEC61850BlobManager::Instance().iblobpusher = pl->BlobPusherCreate();
    IEC61850BlobManager::Instance().blobDestroy = [pl](IBlobPusher *bp) {
      return pl->BlobPusherDestory(bp);
    };
    std::unordered_map<std::string, std::string> config;
    pl->GetCollectConfig(config);
    CollectConfig::Instance().ConfigSet(config);
  } else {
    Error("load iec61850driver failed ,parm ISouthPlatform is nullptr !");
    return -1;
  }

  return 0;
}

// 释放驱动，在卸载动态库前调用一次
IEC61850_EXPORT int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/
IEC61850_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  std::shared_ptr<Board> board;
  auto res = IEC61850BoardManager::Instance().AddBoard(boardInfo, board);
  if (res < 0) return res;
  return AgentManager::Instance().AddBoard<IEC61850Agent>(board);
}

IEC61850_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  Info("Add board:{}", board_info.resource_id);
  IEC61850BoardManager::Instance().UpdateBoard(board_info);
  BoardInfo info = board_info;
  std::shared_ptr<Board> board = IEC61850BoardBuilder::Instance().Build(info);
  return AgentManager::Instance().AddBoard<IEC61850Agent>(board);
}

IEC61850_EXPORT int DeleteBoard(const std::string &board_id) {
  IEC61850BoardManager::Instance().DeleteBoard(board_id);
  return 0;
}

IEC61850_EXPORT int UpdateTemplate(const std::string &board_type) {
  IEC61850BoardManager::Instance().UpdateTemplate(board_type);
  return 0;
}

IEC61850_EXPORT int GetConfigUI(const std::string &protocol,
                                std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
IEC61850_EXPORT int GetValue(const std::vector<std::string> &ids,
                             std::vector<SpotValue> &values) {
  SpotValueManager::Instance().GetValue(ids, values);
  return 0;
}

IEC61850_EXPORT int GetMetrics(const std::string &id, BoardMetric &boardMetric,
                               std::vector<OrderMetric> &ordeMetric) {
  MetricManager::Instance().GetMetric(id, boardMetric, ordeMetric);
  return 0;
}

// 设置测点值,
// TODO:这里是同步接口
IEC61850_EXPORT int Control(
    const std::string &board_id, const std::string &spot_id,
    const std::variant<int64_t, double, std::string> &value) {
  Info("{} called,boardid: {} ,spot_id :{}", __FUNCTION__, board_id, spot_id);
  auto brd = IEC61850BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) return -1;

  if (auto kv = brd->cmdById_.find(spot_id); kv != brd->cmdById_.end()) {
    std::variant<int64_t, double, std::string> valNew = value;
    auto cmdNew = kv->second->Clone(valNew);
    if (cmdNew == nullptr) {
      Error("Clone Error , can't get cmd");
      return -2;
    }
    auto cmd = std::dynamic_pointer_cast<Command>(cmdNew);
    int result = cmd->DO(CommandStatus::kStatusOK);
    std::cout << "control result = " << result << std::endl;
    Info("IEC61850:  control board {} spots {}  result = {}", board_id, spot_id,
         result);
    return result;
  }

  //兼容标准化id构成的测点id
  std::vector<std::string> vec = absl::StrSplit(spot_id, "_");
  if (vec.size() >= 5) {
    std::string standID = vec[2] + "_" + vec[3] + "_" + vec[4];
    for (auto &c : brd->cmdById_) {
      std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(c.second);
      if (!cmd->spots_.empty() && cmd->spots_[0]->standard_id == standID) {
        auto valNew = value;
        auto cmdNew = c.second->Clone(valNew);
        if (cmdNew == nullptr) {
          Error("Clone Error , can't get cmd");
          return -2;
        }
        std::shared_ptr<Command> cmd = std::dynamic_pointer_cast<Command>(cmdNew);

        if (cmd != nullptr) {
          int result = cmd->DO(CommandStatus::kStatusOK);
          std::cout << "control result = " << result << std::endl;
          Info("IEC61850:  control board {} spots {}  result = {}", board_id, spot_id,
               result);
          return result;
        }
      }
    }
  }

  return -1;
}

IEC61850_EXPORT int StartBoardCollect(
    const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = IEC61850BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
      auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);
      iec61850_board->model->startAll();
    }
  }
  return 0;
}

IEC61850_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = IEC61850BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
      auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);
      iec61850_board->model->stopAll();
    }
    Info("board {} stops collecting ", board_id);
  }
  return 0;
}

/***********************************新增定值功能接口*************************************/

//选择SG，选择后变成激活SG
IEC61850_EXPORT int SelectActiveSG(
    const std::string &board_id, const std::string &spot_id,
    const std::variant<int64_t, double, std::string> &value) {
  return 0;
}

//选择此SG，此SG变成编辑的SG
IEC61850_EXPORT
int SelectEditSG(const std::string &board_id, const std::string &spot_id,
                 const std::variant<int64_t, double, std::string> &value) {
  return 0;
}

//设置定值接口，只能设置已被选择，正在编辑的定值
IEC61850_EXPORT
int SetEditSG(const std::string &board_id, const std::string &spot_id,
              const std::variant<int64_t, double, std::string> &value) {
  return 0;
}

//确认SG新值，该值（FC==SE）已被选择并编辑，或者为激活的SG（FC==SG）
IEC61850_EXPORT int ConfirmEditSGValues(
    const std::string &board_id, const std::string &spot_id,
    const std::variant<int64_t, double, std::string> &value) {
  return 0;
}

//从SG读值，该SG(FC==GE)已被选择并编辑，或者为激活的SG(FC==SG)
IEC61850_EXPORT int GetSGValues(const std::string &board_id,
                                const std::string &spot_id) {
  return 0;
}

//读取SGCB全部属性值
IEC61850_EXPORT int GetSGCBValues(const std::string &board_id,
                                  const std::string &spot_id) {
  return 0;
}

/**************************************调试辅助接口********************************/
IEC61850_EXPORT int TestConnection(const std::string &board_id,
                                   std::vector<int> &error_codes) {
  auto brd = IEC61850BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) {
    error_codes.push_back(99);  //参数错误
    return 0;
  }

  auto iec61850Board = std::dynamic_pointer_cast<IEC61850Board>(brd);

  int sts = iec61850Board->testIedConnect();
  if (sts == IedClientError::IED_ERROR_TIMEOUT) {
    error_codes.push_back(98);  //超时
  }

  if ((sts >= 10 && sts <= 13) || sts == 5) {
    error_codes.push_back(16);  //发送失败
  } else if (sts == IedClientError::IED_ERROR_OK) {
    error_codes.push_back(0);  //收发成功
    error_codes.push_back(0);
  } else {
    error_codes.push_back(0);  //发送成功
    error_codes.push_back(17);
  }
  return 0;
}

IEC61850_EXPORT int AdvancedRPC(const std::string &board_id,
                                const std::string &url,
                                const std::string &params,
                                std::string &result) {
  auto board = IEC61850BoardManager::Instance().GetBoard(board_id);
  auto iec61850Board = std::dynamic_pointer_cast<IEC61850Board>(board);

  if (board == nullptr || iec61850Board == nullptr) {
    return -1;
  }
  if (url == "debug/start") {
    board->SetDebug(params);
  } else if (url == "debug/stop") {
    board->SetDebug(params);
  } else if (url == "debug/info") {
    //前端页面会调用这个获取调试信息的接口，每次调用这个接口，要去检查设备是否处于调试状态，否则要开启调试。每次调用这个接口默认
    // board->GetDebugLog(params, result);
    iec61850Board->getDebugInfo(params, result);
  } else if (url == "capture/start") {
    result = board->StartTrace(params);
  } else if (url == "capture/stop") {
    result = board->StopTrace(params);
  } else if (url == "capture/status") {
    result = board->capture_.Status();
    Info("IEC61850:  AdvancedRPC Enter 3");
  } else if (url == "board/commands") {  //获取板卡的命令参数
    board->GetCommands(result);
  }

  auto iter = iec61850Board->model->businessPool.find("settingGroupManager");
  if (iter == iec61850Board->model->businessPool.end()) {
    return -1;
  }
  auto SGBusiness = std::dynamic_pointer_cast<SettingGroupManager>(iter->second);
  if (url == "ListSettingGroups") {
    return SGBusiness->ListSettingGroups(params, result);
  } else if (url == "GetSettingGroupPreset") {
    return SGBusiness->GetSettingGroupPreset(params, result);
  } else if (url == "GetEnableSettingGroupPreset") {
    return SGBusiness->GetEnableSettingGroupPreset(params, result);
  } else if (url == "BeginUpdateSettingGroupPreset") {
    return SGBusiness->BeginUpdateSettingGroupPreset(params, result);
  } else if (url == "CommitUpdateSettingGroupPreset") {
    return SGBusiness->CommitUpdateSettingGroupPreset(params, result);
  } else if (url == "EnableSettingGroupPreset") {
    return SGBusiness->EnableSettingGroupPreset(params, result);
  } else if (url == "ListSetPoints") {
    return SGBusiness->ListSettingValues(params, result);
  } else if (url == "BatchUpdateSetPoints") {
    return SGBusiness->UpdateSettingValues(params, result);
  }
  return 0;
}

IEC61850_EXPORT int InitAddBoard(const BoardInfo &boardInfo) {
  Info("init Add board:{}", boardInfo.resource_id);
  std::shared_ptr<Board> board;
  auto res = IEC61850BoardManager::Instance().AddBoard(boardInfo, board);
  if (res < 0) return res;
  return AgentManager::Instance().InitAddBoard<IEC61850Agent>(board);
}

IEC61850_EXPORT int StartCollectAfterInit() {
  return AgentManager::Instance().StartCollectAfterInit();
}