// #include <iostream>

// #include "agent.h"
// #include "agent_manager.cpp"
// #include "agent_manager.h"
// #include "board.h"
// #include "board_manager.cpp"
// #include "board_manager.h"
// #include "iec104/iec104board.h"
// #include "iec104_agent.h"
// #include "iec104_command_builder.h"
// #include "log/log.h"
// #include "spot_value_manager.h"

// using namespace std;

// #define IEC104_EXPORT __attribute__((visibility("default")))

// // agent 需要实现的接口
// /******************************************************************************/
// // 初使化采集驱动，加载动态库时会调用一次
// IEC104_EXPORT int InitDrv(ISouthPlatform *pl) {
//   Info("InitDrv Iec104");
//   SpotValueManager::Instance().AddSpotChangedHandler(
//       [pl](const SpotValue &brdVal, const std::vector<SpotValue> &spots) {
//         if (pl != nullptr) {
//           pl->PushValue(brdVal, spots);
//         }
//       });

//   IEC104board::Instance();
//   //  LoadManager::SetTemplateDir(
//   //      "/home/xbrother/xboard.v2/xboard.v2/configs/xtemplate/drivers/zh-CN/");

//   Info("InitDrv Iec104 End");
//   return 0;
// }

// // 释放驱动，在卸载动态库前调用一次
// IEC104_EXPORT int FreeDrv() {
//   Info("FreeDrv Iec104");
//   //停止所有业务线程
//   //清除所有内存对象
//   return 0;
// }

// /*************************************************************************/
// IEC104_EXPORT int AddBoard(const BoardInfo &boardInfo) {
//   Info("AddBoard resource_id:{}", boardInfo.resource_id);
//   Info("AddBoard transfer_param:{}", boardInfo.transfer_param);

//   std::shared_ptr<Board> board;
//   auto res =
//       BoardManager::Instance().AddBoard<Iec104CommandBuilder>(boardInfo, board);
//   if (res < 0) return res;
//   return AgentManager::Instance().AddBoard<Iec104Agent>(board);
// }

// IEC104_EXPORT int UpdateBoard(const BoardInfo &board_info) {
//   Info("UpdateBoard :{}", board_info.resource_id);
//   DeleteBoard(board_info.resource_id);
//   AddBoard(board_info);

//   return 0;
// }

// IEC104_EXPORT int DeleteBoard(const std::string &board_id) {
//   Info("DeleteBoard :{}", board_id);
//   BoardManager::Instance().DeleteBoard(board_id);

//   return 0;
// }

// IEC104_EXPORT int UpdateTemplate(const std::string &board_type) {
//   Info("UpdateTemplate :{}", board_type);
//   BoardManager::Instance().UpdateTemplate<Iec104CommandBuilder>(board_type);
//   return 0;
// }

// IEC104_EXPORT int GetConfigUI(const std::string &protocol,
//                               std::string &params) {
//   //直接读取json数据返回
//   return 0;
// }

// // 实时测点，支持获取一批测点的实时采集值
// IEC104_EXPORT int GetValue(const std::vector<std::string> &ids,
//                            std::vector<SpotValue> &values) {
//   Debug("GetValue ...");
//   SpotValueManager::Instance().GetValue(ids, values);
//   for (const auto &val : values) {
//     Debug("GetValue {} {} {}", val.id, val.resource_id, val.value);
//   }
//   return 0;
// }

// // 设置测点值,
// // IEC104不支持设置操作，该接口直接返回
// IEC104_EXPORT int Control(
//     const std::string &board_id, const std::string &spot_id,
//     const std::variant<int64_t, double, std::string> &value) {
//   auto brd = BoardManager::Instance().GetBoard(board_id);

//   if (brd == nullptr) return -1;

//   return 0;
// }

// // 驱动自己控制采集，不接受框架的采集调度
// IEC104_EXPORT int StartBoardCollect(const std::vector<std::string> &board_ids) {
//   Info("StartBoardCollect ");
//   for (auto board_id : board_ids) {
//     Info("StartBoardCollect {} atart ...", board_id);
//     IEC104board::Instance()->StartCollect(board_id);
//     Info("StartBoardCollect {} end", board_id);
//   }
//   return 0;
// }

// IEC104_EXPORT int StopBoardCollect(const std::vector<std::string> &board_ids) {
//   Info("StopBoardCollect ");
//   for (auto board_id : board_ids) {
//     Info("StopBoardCollect {} start ...", board_id);
//     IEC104board::Instance()->StopCollect(board_id);
//     Info("StopBoardCollect {} end", board_id);
//   }
//   return 0;
// }

// /**************************************调试辅助接口********************************/
// IEC104_EXPORT int TestConnection(const std::string &board_id,
//                                  std::vector<int> &error_codes) {
//   auto brd = BoardManager::Instance().GetBoard(board_id);

//   if (brd == nullptr) {
//     error_codes.push_back(99);  //参数错误
//     return 0;
//   }
//   int sts = brd->TestConnect();
//   if (sts < 0) {
//     error_codes.push_back(98);  //超时
//   }
//   sts &= 0xff;
//   if (sts == CommandStatus::kStatusSendFail) {
//     error_codes.push_back(sts);  //发送失败
//   } else if (sts == CommandStatus::kStatusOK) {
//     error_codes.push_back(0);  //收发成功
//     error_codes.push_back(0);
//   } else if (sts == CommandStatus::kStatusNoResponse ||
//              sts == CommandStatus::kStatusResponseErr) {
//     error_codes.push_back(0);  //发送成功
//     error_codes.push_back(sts);
//   } else {
//     error_codes.push_back(sts);
//   }
//   return 0;
// }

// IEC104_EXPORT int AdvancedRPC(const std::string &board_id,
//                               const std::string &url, const std::string &params,
//                               std::string &result) {
//   auto board = BoardManager::Instance().GetBoard(board_id);
//   if (board == nullptr) {
//     return -1;
//   }
//   if (url == "debug/start") {
//     board->SetDebug(params);
//   } else if (url == "debug/stop") {
//     board->SetDebug(params);
//   } else if (url == "debug/info") {
//     //前端页面只会调用这个获取调试信息的接口，每次调用这个接口，要去检查设备是否处于调试状态，否则要开启调试。每次调用这个接口默认
//     board->GetDebugLog(params, result);
//     //组成json数据包

//   } else if (url == "capture/start") {
//     result = board->StartTrace(params);
//   } else if (url == "capture/stop") {
//     result = board->StopTrace(params);
//   } else if (url == "capture/status") {
//     result = board->capture_.Status();
//   } else if (url == "board/commands") {  //获取板卡的命令参数
//     board->GetCommands(result);
//   } else {
//     result = "not found";
//   }
//   return 0;
// }
