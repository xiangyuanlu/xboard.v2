#include <board.h>
#include <command_executor.h>
#include <fmt/core.h>

#include <cstring>
#include <functional>

#include "command_log.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;

int PingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog) {
  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点
  std::variant<int64_t, double, std::string> result;
  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();
  for (auto& spot : spotList) {
    // if (spot->spot_type == XbrotherSpotType::SControl) continue;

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

CommandStatus PingpongCommandExecutor::WaitPrevCmd(Board& board) {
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

int PingpongCommandExecutor::WaitThisCmd(Board& board, Command& command) {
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
}

CommandStatus PingpongCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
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
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      return CommandStatus::kStatusStop;
    }
  }
  command.forceExec_ = false;  //做完一次采集，就将强制执行清空
  std::shared_ptr<CommandLog> cmdLog;
  //使用了RAII 特性，函数返回前统一作下延时
  defer _{nullptr, [&](auto&&) {
            if (cmdLog != nullptr) {
              board->AddDebugLog(cmdLog);
            }
            WaitThisCmd(*board, command);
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
  command.request_->pack();
  command.response_->buf.clear();
  transfer.Flush();
  int rc = transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());
  if (command.inTrace) {
    command.request_->timestamp = std::chrono::system_clock::now();
  }
  if (rc <= 0) {
    if (cmdLog != nullptr) {
      cmdLog->errCode_ = CommandStatus::kStatusSendFail;
    }
    return CommandStatus::kStatusSendFail;
  }
  if (cmdLog != nullptr) {
    cmdLog->LogRequest((const char*)command.request_->buf.data(), command.request_->buf.size());
  }
  bool firstRcv = true;

  char buffer[2048];
  command.response_->buf.clear();
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 2048, firstRcv ? -1 : 20);
    firstRcv = false;
    if (sz <= 0) {
      break;
    }

    if (command.inTrace && command.response_->buf.size() <= 0) {
      command.response_->timestamp = std::chrono::system_clock::now();
    }
    int length = command.response_->buf.size();
    command.response_->buf.resize(sz + length);
    std::memcpy(&command.response_->buf[length], buffer, sz);

    // >0 代表解析成功，=0 代表数据包还未收全  <0 代表解析失败
    int parseResult = command.response_->unpack();
    if (parseResult > 0) {
      done = true;
      break;
    }
    if (parseResult < 0) {
      break;
    }
  }

  if (cmdLog != nullptr) {
    cmdLog->LogResponse((const char*)command.response_->buf.data(), command.response_->buf.size());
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

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  int cmdSts = Do(cmd, transfer);
  if (command.retryNum_ >= Board::MaxTryNum && ((cmdSts & 0xf0) == 0x10)) {
    cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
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
      PushValue(command, command.xSts_, nullptr);
    }
  }

  if (auto brd = command.board_.lock(); brd != nullptr) {
    brd->capture_.Capture(command);
    brd->status_.SetCommandState(brd->board_info_->resource_id, command);
  }
  return cmdSts;
}