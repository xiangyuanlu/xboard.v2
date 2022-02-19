#include <board.h>
#include <command_executor.h>

#include "command_log.h"
#include "spot_value_manager.h"

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);

  if (command.skiped) return 0;
  auto board = command.board_.lock();
  if (board == nullptr) return -1;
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
  int recv_len = 0;

  char buffer[512];
  command.response_->buf.clear();
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 512, recv_len == 0 ? -1 : 20);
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

  if (done) {
    //解析测点

    std::vector<SpotValue> valList;

    auto& spotList = command.spots_;
    std::variant<int64_t, double, std::string> result;
    for (auto spot : spotList) {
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

    SpotValueManager::Instance().AddValue(valList);
  }

  if (cmdLog != nullptr) {
    board->AddDebugLog(cmdLog);
  }
  // 命令采集间隔
  int cmdInterval = board->board_info_->limit_interval;
  if (cmdInterval > 0) {
    //当有写指令的时候，不应该再延时一个采集周期(可能>5秒)了，会影响写指令的实时性
    //可能有些设备命令间隔太小会出问题，还是给个20ms的延时
    if (board->write_commands_.size() < 1) {
      std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(std::min(20, cmdInterval)));
    }
  }

  return 0;
}