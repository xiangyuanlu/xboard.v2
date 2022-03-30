#include "iio_command_executor.h"

#include <board.h>

#include <iostream>

#include "command_log.h"
#include "protocol/iio_command.h"
#include "protocol/io_utils.h"
#include "spot_value_manager.h"
int IIOCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  IIOCommand& command = dynamic_cast<IIOCommand&>(cmd);

  if (command.skiped) return 0;
  auto board = command.board_.lock();
  if (board == nullptr) return -1;
  std::shared_ptr<CommandLog> cmdLog;
  if (command.inDebug) {
    cmdLog = std::make_shared<CommandLog>(command.id_);
  }

  std::vector<SpotValue> valList;
  for (auto&& param : command.iioParams_) {
    int id = std::get<0>(param);
    if (auto kv = board->spotByIdx_.find(id); kv != board->spotByIdx_.end()) {
      auto spot = kv->second;
      std::string& arg1 = std::get<1>(param);
      if (arg1 == "ai") {
        switch (command.type_) {
          case IIOType::kIIORBC02: {
            auto [rc, value] = IOUtils::GetRBC02AV(std::get<2>(param), std::get<3>(param));

            valList.emplace_back(spot->resource_id, std::to_string(value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;

          case IIOType::kIIORBB: {
            auto [rc, value] = IOUtils::GetRBBAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
            valList.emplace_back(spot->resource_id, std::to_string(value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;
          case IIOType::kIIORBC: {
            auto [rc, value] = IOUtils::GetRBCAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
            valList.emplace_back(spot->resource_id, std::to_string(value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;
          default:
            break;
        }
      } else if (arg1 == "aidi") {
        auto [rc, value] = IOUtils::GetRBBAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
        if (spot->value_type == XbrotherValueType::VInt) {  //用电压的ADC采集数值 来判断是否是 高电平 还是低电平
          valList.emplace_back(spot->resource_id, std::to_string((value * 720 > 1) ? 1 : 0),
                               rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
        } else {
          valList.emplace_back(spot->resource_id, std::to_string(value),
                               rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
        }

      } else if (arg1 == "bat") {
        auto [rc, value] = IOUtils::GetBattery(std::get<2>(param), std::get<3>(param), std::get<4>(param));
        valList.emplace_back(spot->resource_id, std::to_string(value),
                             rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
      } else if ((arg1 == "di") || (arg1 == "do")) {
        switch (command.type_) {
          case IIOType::kIIORBC02:
          case IIOType::kIIORBC02Obsolete:
          case IIOType::kIIORBA02:
          case IIOType::kIIOXBM:
          case IIOType::kIIORBA:
          case IIOType::kIIORBB:
          case IIOType::kIIORBC:
          case IIOType::kIIORBCRJ45: {
            auto [rc, value] = IOUtils::GetIO(std::get<2>(param));

            valList.emplace_back(spot->resource_id, std::to_string(value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;

          case IIOType::kIIOLightingA:
          case IIOType::kIIOLightingB: {
            auto [rc, value] = IOUtils::GetThunderAIO(std::get<2>(param), std::get<3>(param));

            valList.emplace_back(spot->resource_id, std::to_string(value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;

          default:
            break;
        }
      }
    }
  }
  if (valList.size() > 0) {
    SpotValue brdVal;
    brdVal.resource_id = board->board_info_->resource_id;
    brdVal.status = board->status_.Value();
    brdVal.value = "";
    brdVal.timestamp = std::time(nullptr);
    SpotValueManager::Instance().AddValue(brdVal, valList);
  }

  if (cmdLog != nullptr) {
    board->AddDebugLog(cmdLog);
  }
  // 命令采集间隔
  int cmdInterval = board->board_info_->limit_interval;

  while (cmdInterval > 100) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    cmdInterval -= 100;
    if (board->write_commands_.size() > 0) {
      cmdInterval = 0;
      break;
    }
  }
  if (cmdInterval > 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
  }

  return 0;
}