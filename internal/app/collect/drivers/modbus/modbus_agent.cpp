#include "../../../../../pkg/boarddef/agent.h"
#include "../pkg/board.h"
#include "../pkg/board_manager.h"
#include "../pkg/worker_manager.h"
#include "modbus_spots_commands_builder.h"
#include "modbus_worker_builder.h"

using namespace std;

// agent 需要实现的接口
/******************************************************************************/
// 初使化采集驱动，加载动态库时会调用一次
int InitDrv(IPlatform *pl)
{
  BoardManager::Instance();
  WorkerManager::Instance();
  shared_ptr<ISpotsCommandsBuilder> spot_command_builder = make_shared<ModbusSpotsCommands>();
  shared_ptr<ModbusWorkerBuilder> worker_builder = make_shared<ModbusWorkerBuilder>();
  BoardManager::Instance().SetSpotsCommandsBuilder(spot_command_builder);
  WorkerManager::Instance().SetWorkerBuilder(worker_builder);
  return 0;
}

// 释放驱动，在卸载动态库前调用一次
int FreeDrv()
{
  //停止所有业务线程
  //清除所有内存对象
  return 0;
}

/*************************************************************************/

int AddBoard(BoardInfo &boardInfo)
{
  BoardManager::Instance().AddBoard(boardInfo);
  auto board = BoardManager::Instance().GetBoard(boardInfo.resource_id);

  auto worker = WorkerManager::Instance().AddBoard(board);

  return 0;
}

int UpdateBoard(shared_ptr<BoardInfo> boardInfo) { return 0; }

int DeleteBoard(std::string board_id)
{
  BoardManager::Instance().DeleteBoard(board_id);
  // WorkerManager::Instance().DeleteBoard(board_id);
  return 0;
}

int UpdateTemplate(std::string template_id) { return 0; }

int GetConfigUI(std::string &params)
{
  //直接读取json数据返回
  return 0;
}

// 实时测点，支持获取一批测点的实时采集值
int GetValue(std::vector<std::string> &ids, std::vector<Spot> &values)
{
  return 0;
}

// 设置测点值
int Control(Spot) { return 0; }

// 告警设置，对于下层支持告警的确认，受理才需要此接口,GUID\确认或受理，平台定义通用json格式
// int SetAlarm(std::string json) TODO

int StartBoardCollect(std::vector<std::string> board_ids) { return 0; }

int StopBoardCollect(std::vector<std::string> board_ids) { return 0; }

// 参数是动态库与前端约定
int AdvanceOperater(std::string board_id, std::string jsonstr) { return 0; }

/**************************************调试辅助接口********************************/
int TestConnection(std::string board_id) { return 0; }

// 一组接口实现
int DebugConnection(std::string board_id) { return 0; }

// int GetProtocol(std::vector<std::string>& protocols);

int CapturePacket(std::string board_id) { return 0; }

// 一组接口实现
int DebugTemplate(std::string template_id) { return 0; }

// 自监控信息
int Debug(std::string url, std::string &result) { return 0; }

// 修改下层资源信息 TODO
// int SetResource(std::string json)
