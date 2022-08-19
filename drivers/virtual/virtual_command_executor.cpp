#include "virtual_command_executor.h"

#include <absl/strings/numbers.h>
#include <board.h>

#include <cstdlib>
#include <ctime>

#include "command_log.h"
#include "protocol/virtual_command.h"
#include "spot_value_manager.h"

int VirtualCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  VirtualCommand& command = dynamic_cast<VirtualCommand&>(cmd);

  if (command.skiped) return 0;
  auto board = command.board_.lock();
  if (board == nullptr) return -1;
  std::shared_ptr<CommandLog> cmdLog;
  if (command.inDebug) {
    // cmdLog = std::make_shared<CommandLog>(command.id_);
  }

  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;

  int timeNow = time(nullptr);
  std::srand(timeNow);

  for (auto spot : spotList) {
    auto vSpot = std::dynamic_pointer_cast<virtual_spot>(spot);
    if (spot->spot_type == XbrotherSpotType::SControl) continue;
    if (auto kv = command.spotArgs_.find(spot->resource_id); kv != command.spotArgs_.end()) {
      if (board->status_.Value() == XbrotherStatus::CommunicationError) {
        valList.emplace_back(spot->id, spot->resource_id, "-", XbrotherStatus::CommunicationError, timeNow);
        continue;

      } else if (board->status_.Value() == XbrotherStatus::StopCollect) {
        valList.emplace_back(spot->id, spot->resource_id, "-", XbrotherStatus::StopCollect, timeNow);
        continue;
      }

      auto& argList = kv->second;
      std::string valTxt;
      if (spot->value_type < XbrotherValueType::VString) {
        float upper = vSpot->upper;
        float lower = vSpot->lower;

        if (argList.size() > 1) {
          absl::SimpleAtof(argList[0], &upper);
          absl::SimpleAtof(argList[1], &lower);
        }

        float randVal = lower + std::rand() * (upper - lower) / RAND_MAX;

        if (spot->value_type == XbrotherValueType::VInt) {
          valTxt = std::to_string(static_cast<int>(randVal));
        } else {
          valTxt = std::to_string(randVal);
        }

      } else {
        if (argList.size() > 0) {
          int randIdx = std::rand() * (argList.size() - 1) / RAND_MAX;
          valTxt = argList[randIdx];
        } else {
          int randLen = static_cast<int>(std::rand() * 16.0f / RAND_MAX + 1);

          for (int i = 0; i < randLen; i++) {
            valTxt.push_back(static_cast<char>(0x21 + (0x7e - 0x21) * 1.0f * std::rand() / RAND_MAX));
          }
        }
      }
      valList.emplace_back(spot->id, spot->resource_id, valTxt, XbrotherStatus::Normal, timeNow);
    }
  }
  if (valList.size() > 0) {
    SpotValue brdVal;
    brdVal.resource_id = board->board_info_->resource_id;

    brdVal.status = (board->status_.Value() == XbrotherStatus::UnKown ? XbrotherStatus::Normal : board->status_.Value());

    brdVal.value = std::to_string((int)brdVal.status);
    brdVal.timestamp = std::time(nullptr);
    SpotValueManager::Instance().AddValue(brdVal, valList);
  }

  if (cmdLog != nullptr) {
    board->AddDebugLog(cmdLog);
  }
  // 命令采集间隔
  int cmdInterval = board->board_info_->limit_interval;

  //只有读命令才按命令间隔进行延时
  if (command.command_type_ == CommandType::ReadCommand) {
    while (cmdInterval > 50) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      cmdInterval -= 50;
      if (board->write_commands_.size() > 0) {
        cmdInterval = 0;
        break;
      }
    }
    if (cmdInterval > 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
    }
  }

  return 0;
}
