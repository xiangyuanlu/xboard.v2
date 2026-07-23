
#include <sys/stat.h>

#include <iostream>
#include <nlohmann/json.hpp>

#include "agent.h"
#include "agent_manager.cpp"
#include "agent_manager.h"
#include "board.h"
#include "board_manager.cpp"
#include "board_manager.h"
#include "log/log.h"
#include "spot_value_manager.h"
#include "universe_agent.h"
#include "universe_command_builder.h"
using namespace std;

#define UNIVERSE_EXPORT __attribute__((visibility("default")))

namespace {

bool HasTransferParameter(const std::string &params,
                          const std::string &key) {
  const std::string token = key + "=";
  size_t position = params.find(token);
  while (position != std::string::npos) {
    if (position == 0 || params[position - 1] == ';') {
      return true;
    }
    position = params.find(token, position + 1);
  }
  return false;
}

void UseLuaUdpServerTransfer(BoardInfo &board_info) {
  constexpr char kPublicTransfer[] = "transfer=UdpServerTransfer";
  constexpr char kLuaTransfer[] = "transfer=LuaUdpServerTransfer";

  if (!HasTransferParameter(board_info.transfer_param, "source_ip") &&
      !HasTransferParameter(board_info.transfer_param, "source_port")) {
    return;
  }

  const size_t position = board_info.transfer_param.find(kPublicTransfer);
  if (position == std::string::npos ||
      (position > 0 && board_info.transfer_param[position - 1] != ';')) {
    return;
  }

  const size_t token_end = position + sizeof(kPublicTransfer) - 1;
  if (token_end < board_info.transfer_param.size() &&
      board_info.transfer_param[token_end] != ';') {
    return;
  }

  board_info.transfer_param.replace(
      position, sizeof(kPublicTransfer) - 1, kLuaTransfer);
}

}  // namespace

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
UNIVERSE_EXPORT int InitDrv(ISouthPlatform *pl) {
  //设置数据推送handler
  SpotValueManager::Instance().AddSpotChangedHandler([pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
    if (pl != nullptr) {
      pl->PushValue(brdVal, spots);
    }
  });
  //获取配置

  std::unordered_map<std::string, std::string> config;
  pl->GetCollectConfig(config);
  CollectConfig::Instance().ConfigSet(config);
  return 0;
}

// 释放驱动，在卸载动态库前调用一次
UNIVERSE_EXPORT int FreeDrv() {
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/
UNIVERSE_EXPORT int AddBoard(const BoardInfo &boardInfo) {
  Info("Add board:{}", boardInfo.resource_id);
  //在入口处检索文件是否被找到
  std::string luaFile, protocolPath;
  CollectConfig::Instance().ConfigGet("alp_protocol_path", protocolPath);
  luaFile = protocolPath + "/" + boardInfo.protocol + "/main.gen.lua";
  if (access(luaFile.c_str(), F_OK) != 0) {
    //兼容初版定制驱动protocol字段带“.lua”后缀
    CollectConfig::Instance().ConfigGet("protocol_path", protocolPath);
    if (boardInfo.protocol.find(".lua") != std::string::npos)
      luaFile = protocolPath + "/" + boardInfo.protocol;
    else
      luaFile = protocolPath + "/" + boardInfo.protocol + ".lua";
    if (access(luaFile.c_str(), F_OK) != 0) {
      Error("Can not find lua file:{}", luaFile);
      return -1;
    }
  }
  struct stat s;
  if (stat(luaFile.c_str(), &s) == 0) {
    if (s.st_mode & S_IFDIR) {
      Error(" lua file path is a diretory :{}", luaFile);
      return -1;
    }
  }

  BoardInfo lua_board_info = boardInfo;
  UseLuaUdpServerTransfer(lua_board_info);

  std::shared_ptr<Board> board;
  auto res = BoardManager::Instance().AddBoard<UniverseCommandBuilder>(
      lua_board_info, board);
  if (res < 0) {
    Error("Constrcut board failed,pleas check the excel:{} for error", boardInfo.board_type);
    return res;
  }
  return AgentManager::Instance().AddBoard<UniverseAgent>(board);
}

UNIVERSE_EXPORT int UpdateBoard(const BoardInfo &board_info) {
  Info("UpdateBoard:{}", board_info.resource_id);
  DeleteBoard(board_info.resource_id);
  AddBoard(board_info);
  return 0;
}

UNIVERSE_EXPORT int DeleteBoard(const std::string &board_id) {
  Info("DeleteBoard:{}", board_id);
  BoardManager::Instance().DeleteBoard(board_id);
  return 0;
}

UNIVERSE_EXPORT int UpdateTemplate(const std::string &board_type) {
  Info("UpdateTemplate:{}", board_type);
  BoardManager::Instance().UpdateTemplate<UniverseCommandBuilder>(board_type);
  return 0;
}

UNIVERSE_EXPORT int GetConfigUI(const std::string &protocol, std::string &params) {
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
UNIVERSE_EXPORT int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) {
  SpotValueManager::Instance().GetValue(ids, values);
  return 0;
}

UNIVERSE_EXPORT int GetMetrics(const std::string &id, BoardMetric &boardMetric,
                               std::vector<OrderMetric> &ordeMetric) {
  MetricManager::Instance().GetMetric(id, boardMetric, ordeMetric);
  return 0;
}

// 设置测点值,
// TODO:这个写测点是个异步接口，同步接口没超时参数的传入

UNIVERSE_EXPORT int Control(const std::string &board_id, const std::string &spot_id, const std::variant<int64_t, double, std::string> &value) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) return -1;

  return brd->Control(spot_id, value);
}

UNIVERSE_EXPORT int StartBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StartCollect();
    } else {
      return 201;
    }
  }
  return 0;
}

UNIVERSE_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
  for (auto board_id : board_ids) {
    auto board = BoardManager::Instance().GetBoard(board_id);
    if (board != nullptr) {
      board->status_.StopCollet();
    } else {
      return 201;
    }
  }

  return 0;
}

/**************************************调试辅助接口********************************/
UNIVERSE_EXPORT int TestConnection(const std::string &board_id, std::vector<int> &error_codes) {
  auto brd = BoardManager::Instance().GetBoard(board_id);

  if (brd == nullptr) {
    error_codes.push_back(99);  //参数错误
    return 0;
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

UNIVERSE_EXPORT int AdvancedRPC(const std::string &board_id, const std::string &url, const std::string &params, std::string &result) {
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
  } else {
    result = "not found";
  }
  return 0;
}

UNIVERSE_EXPORT int InitAddBoard(const BoardInfo &boardInfo) {
  Info("init Add board:{}", boardInfo.resource_id);
  //在入口处检索文件是否被找到
  std::string luaFile, protocolPath;
  CollectConfig::Instance().ConfigGet("alp_protocol_path", protocolPath);
  luaFile = protocolPath + "/" + boardInfo.protocol + "/main.gen.lua";
  if (access(luaFile.c_str(), F_OK) != 0) {
    //兼容初版定制驱动protocol字段带“.lua”后缀
    CollectConfig::Instance().ConfigGet("protocol_path", protocolPath);
    if (boardInfo.protocol.find(".lua") != std::string::npos)
      luaFile = protocolPath + "/" + boardInfo.protocol;
    else
      luaFile = protocolPath + "/" + boardInfo.protocol + ".lua";
    if (access(luaFile.c_str(), F_OK) != 0) {
      Error("Can not find lua file:{}", luaFile);
      return -1;
    }
  }
  struct stat s;
  if (stat(luaFile.c_str(), &s) == 0) {
    if (s.st_mode & S_IFDIR) {
      Error(" lua file path is a diretory :{}", luaFile);
      return -1;
    }
  }

  BoardInfo lua_board_info = boardInfo;
  UseLuaUdpServerTransfer(lua_board_info);

  std::shared_ptr<Board> board;
  auto res = BoardManager::Instance().AddBoard<UniverseCommandBuilder>(
      lua_board_info, board);
  if (res < 0) {
    Error("Constrcut board failed,pleas check the excel:{} for error",
          boardInfo.board_type);
    return res;
  }
  return AgentManager::Instance().InitAddBoard<UniverseAgent>(board);
}

UNIVERSE_EXPORT int StartCollectAfterInit() {
  return AgentManager::Instance().StartCollectAfterInit();
}
