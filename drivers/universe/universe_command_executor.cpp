#include "universe_command_executor.h"

#include <board.h>
#include <fmt/core.h>

#include <cstring>
#include <functional>

#include "command_log.h"
#include "protocol/universe_command.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;
UniverseCommandExecutor::UniverseCommandExecutor(const std::string& luaFile) { int r = runtime.LoadFile(luaFile); }
int UniverseCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  UniverseCommand& command = dynamic_cast<UniverseCommand&>(cmd);
  runtime.SetTransfer(&transfer);
  auto& flows = command.Flows();

  for (auto& flow : flows) {
    auto [r, msg] = flow->DO(runtime);
    if (r > 0) {
      break;
    }
  }

  return 0;
}

CommandStatus UniverseCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  UniverseCommand& command = dynamic_cast<UniverseCommand&>(cmd);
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
    // cmdLog = std::make_shared<CommandLog>(command.id_);
    // cmdLog->errCode_ = CommandStatus::kStatusUnkown;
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

  //执行LUA
  runtime.SetTransfer(&transfer);
  auto& flows = command.Flows();
  int msgLen = 0;
  for (auto& flow : flows) {
    auto [r, m] = flow->DO(runtime);
    if (r > 0) {
      msgLen = r;
      command.response_->buf.resize(m.size());
      std::memcpy(&command.response_->buf[0], m.data(), m.size());
      break;
    } else if (r < 0) {
      msgLen = r;
      break;
    }
  }
  if (cmdLog != nullptr) {
    // cmdLog->LogResponse((const char*)command.response_->buf.data(), command.response_->buf.size());
  }

  if (msgLen <= 0) {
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