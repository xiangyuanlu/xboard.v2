#include <board.h>
#include <command_executor.h>

#include "command_log.h"
#include "spot_value_manager.h"

int PingpongCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);

  if (command.skiped) return 0;
  auto board = command.board_.lock();
  if (board == nullptr) return 1;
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
        return 2;  // TODO:: 错误码 要去定义 和统一规化
      }
    }
    if (waitTime > 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(waitTime));
    }
  }

  std::shared_ptr<CommandLog> cmdLog;
  if (command.inDebug) {
    cmdLog = std::make_shared<CommandLog>(command.id_);
  }
  command.request_->pack();
  command.response_->buf.clear();
  transfer.Flush();
  transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());

  if (cmdLog != nullptr) {
    cmdLog->LogRequest((const char*)command.request_->buf.data(), command.request_->buf.size());
  }
  bool firstRcv = true;

  char buffer[512];
  command.response_->buf.clear();
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 512, firstRcv ? -1 : 20);
    firstRcv = false;
    if (sz <= 0) {
      break;
    }
    for (int i = 0; i < sz; ++i) {
      command.response_->buf.push_back(buffer[i]);
    }
    if (command.response_->unpack() > 0) {  //解包成功

      done = true;
      break;
    }
  }

  if (cmdLog != nullptr) {
    cmdLog->LogResponse((const char*)command.response_->buf.data(), command.response_->buf.size());
  }

  if (done == false) {
    if (cmdLog != nullptr) {
      board->AddDebugLog(cmdLog);
    }
    return 2;
  }

  //解析测点

  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  std::variant<int64_t, double, std::string> result;
  for (auto spot : spotList) {
    if (spot->spot_type == XbrotherSpotType::SControl) continue;
    unsigned char* buffer = command.response_->buf.data();
    int size = command.response_->buf.size();
    if (spot->spot_parser_->Parse(buffer, size, result)) {
      spot->lastValue_ = result;

      std::string valTxt;
      switch (result.index()) {
        case 0:
          valTxt = std::to_string(std::get<0>(result));
          break;
        case 1:
          valTxt = std::to_string(std::get<1>(result));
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

      valList.emplace_back(spot->resource_id, valTxt, XbrotherStatus::Normal, std::time(nullptr));
    }
  }
  if (valList.size() > 0) SpotValueManager::Instance().AddValue(valList);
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
        return 0;
      }
    }
    if (cmdInterval > 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
    }
  }

  return 0;
}

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  int rc = Do(cmd, transfer);

  command.Notify(rc);
  return rc;
}