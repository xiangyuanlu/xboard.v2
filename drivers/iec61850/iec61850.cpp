#include <iostream>

#include "agent.h"
#include "agent_manager.h"
#include "blob_info.h"
#include "board.h"
#include "board_manager.h"
#include "iec61850_agent_builder.h"
#include "iec61850_board.h"
#include "iec61850_board_builder.h"
#include "iec61850_command_builder.h"
#include "log/log.h"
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
  BoardManager::Instance();
  AgentManager::Instance();
  shared_ptr<IEC61850CommandBuilder> spot_command_builder =
      std::make_shared<IEC61850CommandBuilder>();
  shared_ptr<IEC61850AgentBuilder> agent_builder =
      std::make_shared<IEC61850AgentBuilder>();
  shared_ptr<IEC61850BoardBuilder> board_builder =
      std::make_shared<IEC61850BoardBuilder>();
  if (pl != nullptr) {
    agent_builder->iblobpusher = pl->BlobPusherCreate();
    agent_builder->blobDestroy = [pl](IBlobPusher *bp) {
      return pl->BlobPusherDestory(bp);
    };
    // std::cout << " iblobpusher == nullptr? " << (agent_builder->iblobpusher
    // == nullptr) << std::endl;
  }
  BoardManager::Instance().SetBoardBuilder(board_builder);
  BoardManager::Instance().SetSpotsCommandsBuilder(
      spot_command_builder);  // 这里设置spot的builder
  AgentManager::Instance().SetAgentBuilder(agent_builder);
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
  Infof("Add board:%s", boardInfo.resource_id.c_str());
  BoardManager::Instance().AddBoard(boardInfo);

  return 0;
}

IEC61850_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  Debugf("AddBoard");
  return 0;
}

IEC61850_EXPORT int DeleteBoard(const std::string &board_id) {
  BoardManager::Instance().DeleteBoard(board_id);
  return 0;
}

IEC61850_EXPORT int UpdateTemplate(const std::string &board_type) {
  BoardManager::Instance().UpdateTemplate(board_type);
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
  // std::cout << "Function GetValue start " << std::endl;
  SpotValueManager::Instance().GetValue(ids, values);
  // std::cout << "Function GetValue" << std::endl;
  return 0;
}

// 设置测点值,
// TODO:这里是同步接口
IEC61850_EXPORT int Control(
    const std::string &board_id, const std::string &spot_id,
    const std::variant<int64_t, double, std::string> &value) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) return -1;

  if (auto kv = brd->cmdById_.find(spot_id); kv != brd->cmdById_.end()) {
    std::variant<int64_t, double, std::string> valNew = value;
    auto cmdNew = kv->second->Clone(valNew);
    if (cmdNew == nullptr) {
      return -3;
    }

    auto cmd = std::dynamic_pointer_cast<Command>(cmdNew);
    int result = cmd->DO(CommandStatus::kStatusOK);
    std::cout << "control result = " << result << std::endl;
    Info("IEC61850:  control board {} spots {}  result = {}", board_id, spot_id,
         result);
    return result;
  }

  std::cout << "find spot failed" << std::endl;
  return -1;
}

IEC61850_EXPORT int StartBoardCollect(
    const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
      auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
      // iec61850_board->iec61850status_ = XbrotherStatus::Normal;

      if (iec61850_board->model->conn->available() == false) {
        iec61850_board->model->conn->Connect(iec61850_board->model->conn->IPA,
                                             iec61850_board->model->conn->IPB,
                                             iec61850_board->model->conn->port);
      }
      if (iec61850_board->model->conn->available() == true) {
        iec61850_board->iec61850status_ = XbrotherStatus::Normal;
        for (auto &par : iec61850_board->model->businessPool) {
          par.second->restart();
        }
      }
    }
  }
  return 0;
}

IEC61850_EXPORT int StopBoardCollect(
    const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
      auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
      iec61850_board->iec61850status_ = XbrotherStatus::StopCollect;
      iec61850_board->model->conn->Close();  // 停止连接
    }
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
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) {
    error_codes.push_back(99);  //参数错误
    return 0;
  }

  auto iec61850Board = std::static_pointer_cast<IEC61850Board>(brd);

  int sts = iec61850Board->testIedConnect();
  if (sts == IedClientError::IED_ERROR_TIMEOUT) {
    error_codes.push_back(98);  //超时
  }

  if (sts >= 10 && sts <= 13 || sts == 5) {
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
  auto board = BoardManager::Instance().GetBoard(board_id);
  if (board == nullptr) {
    return -1;
  }
  if (url == "debug/start") {
    board->SetDebug(params);
    Info("debug/start");
  } else if (url == "debug/stop") {
    Info("debug/stop");
    board->SetDebug(params);
  } else if (url == "debug/info") {
    Info("debug/info");
    //前端页面只会调用这个获取调试信息的接口，每次调用这个接口，要去检查设备是否处于调试状态，否则要开启调试。每次调用这个接口默认
    // board->GetDebugLog(params, result);
    auto iec61850Board = std::static_pointer_cast<IEC61850Board>(board);
    // iec61850Board->getDebugInfo(params, result);

  } else if (url == "capture/start") {
    Info("capture/start");
    result = board->StartTrace(params);
  } else if (url == "capture/stop") {
    Info("capture/stop");
    result = board->StopTrace(params);
  } else if (url == "capture/status") {
    Info("capture/status");
    result = board->capture_.Status();
  } else if (url == "board/commands") {  //获取板卡的命令参数
    Info("board/commands");
    board->GetCommands(result);
  }
  return 0;
}
