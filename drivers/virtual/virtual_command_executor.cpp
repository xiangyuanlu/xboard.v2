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

  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;

  int timeNow = time(nullptr);
  std::srand(timeNow);
  int cmdSts = 0;
  BoardMetric boardMetric;
  boardMetric.resource_id_ = board->board_info_->resource_id;
  OrderMetric orderMetric;
  orderMetric.id_ = command.id_;
  SpotValueManager::Instance().GetMetric(
      boardMetric.resource_id_, orderMetric.id_, boardMetric, orderMetric);
  auto begin_timestamp = std::chrono::system_clock::now();
  if (command.command_type_ == CommandType::ReadCommand) {
    for (auto spot : spotList) {
      boardMetric.sum_count_++;
      orderMetric.sum_count_++;
      auto vSpot = std::dynamic_pointer_cast<virtual_spot>(spot);
      cmdSts = CommandStatus::kStatusOK;
      command.xSts_ = XbrotherStatus::Normal;
      std::string valTxt;
      if (board->status_.Value() == XbrotherStatus::CommunicationError) {
        valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, "-", XbrotherStatus::CommunicationError, timeNow);
        cmdSts = CommandStatus::kStatusResponseErr;
        boardMetric.other_error_count_++;
        orderMetric.other_error_count_++;
        continue;

      } else if (board->status_.Value() == XbrotherStatus::StopCollect) {
        valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, "-", XbrotherStatus::StopCollect, timeNow);
        cmdSts = CommandStatus::kStatusStop;
        continue;
      }

      if (spot->spot_type == XbrotherSpotType::SControl) {
        switch (spot->lastValue_.index()) {
          case 0:
            valTxt = std::to_string(std::get<0>(spot->lastValue_));
            break;
          case 1:
            valTxt = std::to_string(std::get<1>(spot->lastValue_));
            break;
          case 2:
            valTxt = std::get<2>(spot->lastValue_);
            break;
        }

        valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, valTxt, XbrotherStatus::StopCollect, timeNow);
        continue;
      }

      if (spot->value_type <= XbrotherValueType::VString) {
        float upper = vSpot->upper;
        float lower = vSpot->lower;

        float randVal = lower + std::rand() * (upper - lower) / RAND_MAX;

        if (spot->value_type == XbrotherValueType::VInt) {
          spot->lastValue_ = randVal;
          valTxt = std::to_string(static_cast<int>(randVal));
        } else {
          spot->lastValue_ = randVal;
          valTxt = std::to_string(randVal);
        }
      }
      // else {
      //   int randLen = static_cast<int>(std::rand() * 16.0f / RAND_MAX + 1);

      //   for (int i = 0; i < randLen; i++) {
      //     valTxt.push_back(static_cast<char>(0x21 + (0x7e - 0x21) * 1.0f * std::rand() / RAND_MAX));
      //   }
      //   spot->lastValue_ = valTxt;
      // }
      valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, valTxt, XbrotherStatus::Normal, timeNow);
    }
    if (valList.size() > 0) {
      SpotValue brdVal;
      brdVal.resource_id = board->board_info_->resource_id;

      brdVal.status = (board->status_.Value() == XbrotherStatus::UnKown ? XbrotherStatus::Normal : board->status_.Value());

      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(
          brdVal, valList, !board->status_.IsEnableValueRule());
    }

    // 命令采集间隔
    //只有读命令才按命令间隔进行延时
    int cmdInterval = board->board_info_->limit_interval;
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
  auto end_timestamp = std::chrono::system_clock::now();
  uint64_t send_interval =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          end_timestamp.time_since_epoch())
          .count() -
      std::chrono::duration_cast<std::chrono::milliseconds>(
          begin_timestamp.time_since_epoch())
          .count();
  orderMetric.sum_send_interval_ += send_interval;
  if (orderMetric.max_send_interval_ < send_interval) {
    orderMetric.max_send_interval_ = send_interval;
  }
  if (orderMetric.min_send_interval_ == 0 ||
      send_interval < orderMetric.min_send_interval_) {
    orderMetric.min_send_interval_ = send_interval;
  }

  orderMetric.average_send_interval_ =
      (orderMetric.max_send_interval_ + orderMetric.min_send_interval_) / 2;
  orderMetric.last_collect_time_ =
      std::chrono::duration_cast<std::chrono::seconds>(
          command.request_->timestamp.time_since_epoch())
          .count();
  SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
  command.Notify(cmdSts);

  if (cmdLog != nullptr) {
    board->AddDebugLog(cmdLog);
  }

  board->capture_.Capture(command);
  board->status_.SetCommandState(board->board_info_->resource_id, command);
  return 0;
}
