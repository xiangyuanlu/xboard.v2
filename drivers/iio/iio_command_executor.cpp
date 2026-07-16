#include "iio_command_executor.h"

#include <board.h>
#include <spdlog/fmt/fmt.h>

#include <iostream>

#include "command_log.h"
#include "log/log.h"
#include "protocol/iio_command.h"
#include "protocol/io_utils.h"
#include "spot_value_manager.h"

using defer = std::shared_ptr<void>;

IIOCommandExecutor::IIOCommandExecutor() {
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc([this](Command &command, XbrotherStatus sts) -> int {
    return PushValue(command, sts); 
  });
}

CommandStatus IIOCommandExecutor::WaitPrevCmd(Board& board) {
  int waitTime = 0;
  {
    std::lock_guard<std::mutex> lock(mtxWaits_);

    if (waitQ_.size() > 0) {
      waitTime = waitQ_.front();
      waitQ_.pop();
    }
  }

  while (waitTime > 50) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    waitTime -= 50;
    if (auto agent = board.agent_.lock(); (agent != nullptr && agent->HasControlCommand())) {
      std::lock_guard<std::mutex> lock(mtxWaits_);
      waitQ_.push(waitTime);
      return CommandStatus::kStatusSchedOut;
    }
  }
  if (waitTime > 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(waitTime));
  }
  return CommandStatus::kStatusOK;
}

int IIOCommandExecutor::WaitThisCmd(Board& board, Command& command) {
  // 命令采集间隔
  int cmdInterval = board.board_info_->limit_interval;
  //只有读命令才按命令间隔进行延时
  if (command.command_type_ == CommandType::ReadCommand) {
    while (cmdInterval > 50) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      cmdInterval -= 50;
      if (auto agent = board.agent_.lock(); (agent != nullptr && agent->HasControlCommand())) {
        std::lock_guard<std::mutex> lock(mtxWaits_);

        waitQ_.push(cmdInterval);
        cmdInterval = 0;
        break;
      }
      if (board.Deleted) {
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

int IIOCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  auto brd = command.board_.lock();
  int cmdSts = Do(cmd, transfer);
  brd->last_command_id_ = command.id_;
  if (command.retryNum_ >= brd->retry_times_ && ((cmdSts & 0xf0) == 0x10)) {
    cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
  }
  if (brd->status_.Value() != XbrotherStatus::StopCollect) {
    if (cmdSts == CommandStatus::kStatusOK) {
      command.reason_ = XbrotherComReason::OK;
      command.retryNum_ = 0;
      PushValue(command, XbrotherStatus::Normal);                      //正常数据
    } else if ((cmdSts & 0xff00) == CommandStatus::kStatusLimitOut) {  //重试超限
      Error("{} Cmd:{} ExecTimes LimitOut,command.retryNum_ :{}>=reach retryTimes:{}", brd->board_info_->resource_id, command.id_, command.retryNum_,
            brd->retry_times_);
      if (cmdSts & 0xf0 == CommandStatus::kStatusResponseErr) {
        command.reason_ = XbrotherComReason::CheckError;
        PushValue(command, XbrotherStatus::ErrorData);  //回包错误
      } else {
        command.reason_ = XbrotherComReason::NoResponse;
        PushValue(command, XbrotherStatus::CommunicationError);  //无回包或者发送失败
      }
    }
  }
  command.Notify(cmdSts);
  command.DO(cmdSts);  //这个是关键步骤，用于Command自定义执行流程。参考assets驱动实现

  if ((cmdSts & 0xff) == 0) {
    command.xSts_ = XbrotherStatus::Normal;
  } else if ((cmdSts & 0xff) == CommandStatus::kStatusStop) {
    command.xSts_ = XbrotherStatus::StopCollect;
  } else if ((cmdSts & 0x0100) == CommandStatus::kStatusLimitOut) {
    command.xSts_ = XbrotherStatus::CommunicationError;
  }
  if (command.xSts_ != command.xStsPrev_) {
    command.xStsPrev_ = command.xSts_;
    if ((command.xSts_ == XbrotherStatus::StopCollect) || (command.xSts_ == XbrotherStatus::CommunicationError)) {
      if (command.xSts_ == XbrotherStatus::CommunicationError) {
        command.reason_ = XbrotherComReason::NoResponse;
      }
      PushValue(command, command.xSts_);
      periodCommandHandler_->AddPeriodCommand(command);
    }
  } else {
    // 一次性数据需要一个周期处理过程，防止单次失败丢失数据
    if ((command.xSts_ == XbrotherStatus::StopCollect) || (command.xSts_ == XbrotherStatus::CommunicationError)) {
      if (command.xSts_ == XbrotherStatus::CommunicationError) {
        command.reason_ = XbrotherComReason::NoResponse;
      }
      periodCommandHandler_->ProcPeriodCommand(command, command.xSts_);
    }
  }

  if (auto brd = command.board_.lock(); brd != nullptr) {
    if (command.inDebug && CommandRealDO(cmdSts)) {
      std::shared_ptr<CommandLog> cmdLog = std::make_shared<CommandLog>(command);
      brd->AddDebugLog(cmdLog);
    }
    brd->capture_.Capture(command);
    brd->status_.SetCommandState(brd->board_info_->resource_id, command);
  }
  return cmdSts;
}

int IIOCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点
  auto now = std::chrono::system_clock::now();
  auto collect_time = std::chrono::time_point_cast<std::chrono::milliseconds>(now).time_since_epoch().count();
  uint8_t reason = command.reason_;
  for (auto& spot : spotList) {
    std::string valTxt;
    switch (spot->lastValue_.index()) {
      case 0:
        valTxt = std::to_string(std::get<0>(spot->lastValue_));
        break;
      case 1:
        valTxt = fmt::format("{:.8G}", std::get<1>(spot->lastValue_));
        break;
      case 2:
        valTxt = std::get<2>(spot->lastValue_);
        break;
    }

    if( sts == XbrotherStatus::StopCollect) {
      collect_time = spot->last_collect_time;
    } else {
      spot->last_collect_time = collect_time;
    }

    valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                         (sts == XbrotherStatus::Normal) ? valTxt : "-", sts,
                         collect_time / 1000, reason);
  }
  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      brdVal.reserve1 = command.reason_;
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
    }
  }

  return 0;
}

CommandStatus IIOCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  IIOCommand& command = dynamic_cast<IIOCommand&>(cmd);
  command.execTime_ = std::chrono::system_clock::now();
  if (command.skiped) return CommandStatus::kStatusSkiped;
  auto board = command.board_.lock();
  if (board == nullptr) return CommandStatus::kStatusNoBoard;

  auto boardSts = board->status_.Value();
  if (command.command_type_ == CommandType::ReadCommand) {
    //要把上次因控制测点的插入,导致读测点延时未做完，下一个读命令要把延时补够
    // 否则，频繁的写测点会打断以前的读测点的节奏，使读测点变得更频繁,反而不利于控制测点的执行效率
    auto ret = WaitPrevCmd(*board);
    if (ret != CommandStatus::kStatusOK) return ret;

    // board 停止采集
    if ((boardSts == XbrotherStatus::StopCollect) && (command.forceExec_ == false)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(30));
      return CommandStatus::kStatusStop;
    }
  }
  command.forceExec_ = false;  //做完一次采集，就将强制执行清空
  //使用了RAII 特性，函数返回前统一作下延时
  defer _{nullptr, [&](auto&&) { WaitThisCmd(*board, command); }};

  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = 0;
  }
  if (command.retryNum_ < 0) {
    command.retryNum_ = 0;
  }
  command.retryNum_++;

  command.request_->buf.clear();
  command.request_->buf.push_back(0);
  command.response_->buf.clear();
  command.response_->buf.push_back(0);
  command.request_->timestamp = std::chrono::system_clock::now();
  BoardMetric boardMetric;
  boardMetric.resource_id_ = board->board_info_->resource_id;
  OrderMetric orderMetric;
  orderMetric.id_ = command.id_;
  MetricManager::Instance().GetMetric(
      boardMetric.resource_id_, orderMetric.id_, boardMetric, orderMetric);
  auto begin_timestamp = std::chrono::system_clock::now();
  if (board->send_collect_num_ == 0){
    auto board_begin_timestamp = std::chrono::system_clock::now();
    boardMetric.board_collect_begin_ = std::chrono::duration_cast<std::chrono::milliseconds>(board_begin_timestamp.time_since_epoch()).count();
  } 
  if (command.command_type_ == CommandType::ReadCommand) {
    //开始做采集动作
    //   std::vector<SpotValue> valList;
    for (auto&& param : command.iioParams_) {
      int id = std::get<0>(param);
      if (auto kv = board->spotByIdx_.find(id); kv != board->spotByIdx_.end()) {
        auto spot = kv->second;
        std::string& arg1 = std::get<1>(param);
        boardMetric.sum_count_++;
        orderMetric.sum_count_++;
        if (arg1 == "ai") {
          switch (command.type_) {
            case IIOType::kIIORBC02: {
              auto [rc, value] = IOUtils::GetRBC02AV(std::get<2>(param), std::get<3>(param));

              std::variant<int64_t, double, std::string> iioResult = value;
              unsigned char dummyData[4];
              if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
                spot->lastValue_ = iioResult;
                if (iioResult.index() == 1) {
                  value = std::get<1>(iioResult);
                }
              } else {
                boardMetric.other_error_count_++;
                orderMetric.other_error_count_++;
                spot->lastValue_ = value;
              }

              //   valList.emplace_back(spot->id, spot->resource_id, fmt::format("{:.3G}", value), rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData,
              //                      std::time(nullptr));
            } break;

            case IIOType::kIIORBB: {
              auto [rc, value] = IOUtils::GetRBBAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
              std::variant<int64_t, double, std::string> iioResult = value;
              unsigned char dummyData[4];
              if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
                spot->lastValue_ = iioResult;
                if (iioResult.index() == 1) {
                  value = std::get<1>(iioResult);
                }
              } else {
                boardMetric.other_error_count_++;
                orderMetric.other_error_count_++;
                spot->lastValue_ = value;
              }
              //    valList.emplace_back(spot->id, spot->resource_id, fmt::format("{:.3G}", value), rc == 0 ? XbrotherStatus::Normal :
              //    XbrotherStatus::ErrorData,
              //                      std::time(nullptr));
            } break;
            case IIOType::kIIORBC: {
              auto [rc, value] = IOUtils::GetRBCAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
              std::variant<int64_t, double, std::string> iioResult = value;
              unsigned char dummyData[4];
              if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
                spot->lastValue_ = iioResult;
                if (iioResult.index() == 1) {
                  value = std::get<1>(iioResult);
                }
              } else {
                boardMetric.other_error_count_++;
                orderMetric.other_error_count_++;
                spot->lastValue_ = value;
              }
              //  valList.emplace_back(spot->id, spot->resource_id, fmt::format("{:.3G}", value), rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData,
              //                      std::time(nullptr));
            } break;
            default:
              break;
          }
        } else if (arg1 == "aidi") {
          auto [rc, value] = IOUtils::GetRBBAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
          std::variant<int64_t, double, std::string> iioResult = value;
          unsigned char dummyData[4];
          if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
            spot->lastValue_ = iioResult;
            if (iioResult.index() == 1) {
              value = std::get<1>(iioResult);
            }
          } else {
            boardMetric.other_error_count_++;
            orderMetric.other_error_count_++;
            spot->lastValue_ = value;
          }

        } else if (arg1 == "bat") {
          auto [rc, value] = IOUtils::GetBattery(std::get<2>(param), std::get<3>(param), std::get<4>(param));
          std::variant<int64_t, double, std::string> iioResult = value;
          unsigned char dummyData[4];
          if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
            spot->lastValue_ = iioResult;
            if (iioResult.index() == 1) {
              value = std::get<1>(iioResult);
            }
          } else {
            boardMetric.other_error_count_++;
            orderMetric.other_error_count_++;
            spot->lastValue_ = value;
          }
          // valList.emplace_back(spot->id, spot->resource_id, std::to_string(value), rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData,
          //                         std::time(nullptr));
        } else if ((arg1 == "di") || (arg1 == "do") || (arg1 == "pi")) {
          // pi means power in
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

              std::variant<int64_t, double, std::string> iioResult = (int64_t)(value == 0 ? 0 : 1);
              unsigned char dummyData[4];
              if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
                spot->lastValue_ = iioResult;
                if (iioResult.index() == 1) {
                  value = std::round(std::get<1>(iioResult));
                }
              } else {
                boardMetric.other_error_count_++;
                orderMetric.other_error_count_++;
                spot->lastValue_ = (int64_t)value;
              }

            } break;

            case IIOType::kIIOLightingA:
            case IIOType::kIIOLightingB: {
              auto [rc, value] = IOUtils::GetThunderAIO(std::get<2>(param), std::get<3>(param));
              std::variant<int64_t, double, std::string> iioResult = (int64_t)value;
              unsigned char dummyData[4];
              if (spot->spot_parser_->Parse(dummyData, 4, iioResult)) {
                spot->lastValue_ = iioResult;
                if (iioResult.index() == 1) {
                  value = std::round(std::get<1>(iioResult));
                }
              } else {
                boardMetric.other_error_count_++;
                orderMetric.other_error_count_++;
                spot->lastValue_ = (int64_t)value;
              }

            } break;

            default:
              break;
          }
        }
      }
      if (board->board_info_->limit_interval <= 100) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
    }
    command.response_->timestamp = std::chrono::system_clock::now();
  } else {
    for (auto&& param : command.iioParams_) {
      std::string& arg1 = std::get<1>(param);

      int ioValue = 0;

      int idx = command.setting_.index();
      if (idx == 0) {
        ioValue = std::get<0>(command.setting_);
      } else if (idx == 2) {
        try {
          ioValue = std::stoi(std::get<2>(command.setting_));
        } catch (...) {
        }
      }

      if (arg1 == "do") {
        std::string& ioPath = std::get<2>(param);
        IOUtils::SetIO(ioPath, ioValue);
        switch (command.type_) {
          case IIOType::kIIORBC02: {                             //彩绘C02 io 有锁存，必须先打开锁存
            IOUtils::SetIO("/sys/class/gpio/gpio174/value", 0);  // OE ->0
            IOUtils::SetIO("/sys/class/gpio/gpio173/value", 1);  // LE->1
          } break;
        }

        switch (command.type_) {
          case IIOType::kIIORBC02: {
            IOUtils::SetIO("/sys/class/gpio/gpio173/value", 0);  // LE->0 lock io
          }

          break;
        }

        switch (command.type_) {
          case IIOType::kIIOLightingA: {
            std::string& channel = std::get<3>(param);
            IOUtils::SetThunderAIO(ioPath, channel, ioValue);
          }

          break;
        }
      }
    }
  }
  if (board->last_command_id_ != command.id_ || board->read_commands_.size() == 1) {
    if (board->send_collect_num_ == 0) {
      board->begin_command_id_ = command.id_;
    }
    board->send_collect_num_++;
  }
  if (((board->send_collect_num_ >= board->read_commands_.size() && board->read_commands_.size() > 1) || (board->send_collect_num_ > board->read_commands_.size() && board->read_commands_.size() == 1)) 
          && (board->begin_command_id_ == command.id_)) {
    board->send_collect_num_ = 0;
    board->begin_command_id_ = command.id_;
    boardMetric.colloct_whole_times_++;
    auto board_end_timestamp = std::chrono::system_clock::now();
    uint64_t internal_one_whole = std::chrono::duration_cast<std::chrono::milliseconds>(board_end_timestamp.time_since_epoch()).count() - boardMetric.board_collect_begin_;
    if (internal_one_whole > boardMetric.max_collect_interval_ ||  boardMetric.max_collect_interval_ == 0) {
      boardMetric.max_collect_interval_ = internal_one_whole;
    }
    if (internal_one_whole < boardMetric.min_collect_interval_ || boardMetric.min_collect_interval_ == 0) {
      boardMetric.min_collect_interval_ = internal_one_whole;
    }
    boardMetric.average_collect_interval_ = (boardMetric.max_collect_interval_ + boardMetric.min_collect_interval_) / 2;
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
  MetricManager::Instance().AddMetric(boardMetric, orderMetric);
  return CommandStatus::kStatusOK;
}
