#include <board.h>
#include <command_executor.h>

#include "spot_value_manager.h"

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);

  auto board = command.board_.lock();
  if (board == nullptr) return -1;
  command.request_->pack();
  command.response_->buf.clear();
  transfer.Flush();
  transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());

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
        switch (result.index()) {
          case 0:
            valList.emplace_back(spot->resource_id, std::to_string(std::get<0>(result)), XbrotherStatus::Normal,
                                 std::time(nullptr));
            break;
          case 1:
            valList.emplace_back(spot->resource_id, std::to_string(std::get<1>(result)), XbrotherStatus::Normal,
                                 std::time(nullptr));
            break;
          case 2:
            valList.emplace_back(spot->resource_id, std::get<2>(result), XbrotherStatus::Normal, std::time(nullptr));
            break;
        }
      }
    }

    SpotValueManager::Instance().AddValue(valList);
  }

  // 命令采集间隔
  int cmdInterval = board->board_info_->limit_interval;
  if (cmdInterval > 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
  }

  return 0;
}