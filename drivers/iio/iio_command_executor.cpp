#include "iio_command_executor.h"

#include <board.h>
#include <fmt/core.h>

#include <iostream>

#include "command_log.h"
#include "protocol/iio_command.h"
#include "protocol/io_utils.h"
#include "spot_value_manager.h"

using defer = std::shared_ptr<void>;

int IIOCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  int rc = Do(cmd, transfer);
  if (command.retryNum_ >= Board::MaxTryNum && (rc != 0)) {
    rc = rc | 0x0100;
  }

  command.Notify(rc);
  command.DO(rc);  //这个是关键步骤，用于Command自定义执行流程。参考assets驱动实现
  if (command.xSts_ != command.xStsPrev_) {
    command.xStsPrev_ = command.xSts_;

    if ((command.xSts_ == XbrotherStatus::StopCollect) || (command.xSts_ == XbrotherStatus::CommunicationError)) {
      PushValue(command, command.xSts_, nullptr);
    }
  }

  if (auto brd = command.board_.lock(); brd != nullptr) {
    brd->capture_.Capture(command);
    brd->status_.SetCommandState(brd->board_info_->resource_id, command);
  }
  return rc;
}

int IIOCommandExecutor::PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog) {
  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点
  std::variant<int64_t, double, std::string> result;
  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();
  for (auto& spot : spotList) {
    if (sts == XbrotherStatus::Normal) {
      if (spot->spot_parser_->Parse(buffer, size, result)) {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        spot->lastValue_ = result;
      }
    } else {
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      result = spot->lastValue_;
    }

    std::string valTxt;
    switch (result.index()) {
      case 0:
        valTxt = std::to_string(std::get<0>(result));
        break;
      case 1:
        valTxt = fmt::format("{:.8G}", std::get<1>(result));
        break;
      case 2:
        valTxt = std::get<2>(result);
        break;
    }

    if (cmdLog != nullptr) {
      std::vector<std::string> args;
      args.push_back(spot->name);
      args.push_back(spot->resource_id);
      args.push_back("1");
      args.push_back(valTxt);
      cmdLog->LogSpot(args);
    }

    valList.emplace_back(spot->resource_id, valTxt, sts, std::time(nullptr));
  }
  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.value = "";
      brdVal.status = brd->status_.Value();
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(brdVal, valList);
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
      if (board->write_commands_.size() > 0) {
        std::lock_guard<std::mutex> lock(mtxWaits_);
        waitQ_.push(waitTime);
        return CommandStatus::kStatusSchedOut;
      }
    }
    if (waitTime > 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(waitTime));
    }

    if (command.xSts_ != boardSts) {
      switch (boardSts) {
        case XbrotherStatus::CommunicationError:
          command.retryNum_ = Board::MaxTryNum;
          PushValue(command, boardSts, nullptr);
          // TODO:: 可以稍作延时
          return CommandStatus::kStatusSendFail;
        case XbrotherStatus::StopCollect:
          command.retryNum_ = Board::MaxTryNum;
          PushValue(command, boardSts, nullptr);
          return CommandStatus::kStatusStop;
        default:
          break;
      }
    }

    // board 停止采集
    if ((boardSts == XbrotherStatus::StopCollect) && (command.forceExec_ == false)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      return CommandStatus::kStatusStop;
    }
  }
  command.forceExec_ = false;
  std::shared_ptr<CommandLog> cmdLog;
  //使用了RAII 特性，函数返回前统一作下延时
  defer _{nullptr, [&](auto&&) {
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
                  std::lock_guard<std::mutex> lock(mtxWaits_);

                  waitQ_.push(cmdInterval);
                  cmdInterval = 0;
                  break;
                }
                if (board->Deleted) {
                  cmdInterval = 0;
                  break;
                }
              }
              if (cmdInterval > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
              }
            }
          }};

  if (command.inDebug) {
    cmdLog = std::make_shared<CommandLog>(command.id_);
    cmdLog->errCode_ = CommandStatus::kStatusUnkown;
  }
  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = 0;
  }
  if (command.retryNum_ < 0) {
    command.retryNum_ = 0;
  }
  command.retryNum_++;
  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = Board::MaxTryNum;
  }

  bool done = true;
  //开始做采集动作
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

            valList.emplace_back(spot->resource_id, fmt::format("{:.5G}", value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;

          case IIOType::kIIORBB: {
            auto [rc, value] = IOUtils::GetRBBAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
            valList.emplace_back(spot->resource_id, fmt::format("{:.5G}", value),
                                 rc == 0 ? XbrotherStatus::Normal : XbrotherStatus::ErrorData, std::time(nullptr));
          } break;
          case IIOType::kIIORBC: {
            auto [rc, value] = IOUtils::GetRBCAV(std::get<2>(param), std::get<3>(param), std::get<4>(param));
            valList.emplace_back(spot->resource_id, fmt::format("{:.5G}", value),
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
          valList.emplace_back(spot->resource_id, fmt::format("{:.5G}", value),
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
    // cmdLog->LogResponse((const char*)command.response_->buf.data(), command.response_->buf.size());
  }

  if (!done) {
    if (command.retryNum_ >= Board::MaxTryNum) {  //重试次数超限,推送这批数据的状态
      if (command.response_->buf.size() <= 0) {
        PushValue(command, XbrotherStatus::CommunicationError, nullptr);
      } else {
        PushValue(command, XbrotherStatus::ErrorData, nullptr);
      }
    }

    if (command.response_->buf.size() > 0) {
      if (cmdLog != nullptr) {
        cmdLog->errCode_ = CommandStatus::kStatusResponseErr;
      }
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    if (cmdLog != nullptr) {
      cmdLog->errCode_ = CommandStatus::kStatusNoResponse;
    }
    return CommandStatus::kStatusNoResponse;  //没有回包
  }
  if (cmdLog != nullptr) {
    cmdLog->errCode_ = CommandStatus::kStatusOK;
  }
  //解析测点

  PushValue(command, XbrotherStatus::Normal, cmdLog.get());

  return CommandStatus::kStatusOK;
}