#include <board.h>
#include <command_executor.h>
#include <config/collect_config.h>
#include <spdlog/fmt/fmt.h>
#include <spdlog/fmt/chrono.h>
#include <absl/strings/numbers.h>

#include <time.h>
#include <cstring>
#include <functional>

#include "command_log.h"
#include "log/log.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;

namespace {
  // std::this_thread::sleep_for in this toolchain's libstdc++ ends up calling
  // clock_nanosleep(CLOCK_REALTIME, 0=relative, ...), which means any wall-clock
  // jump (e.g. cron-driven `ntpdate -b`) can stretch the requested sleep into
  // minutes or days and freeze the calling collect thread. Use CLOCK_MONOTONIC.
  inline void monotonic_sleep_ms(int ms) {
    if (ms <= 0) return;
    struct timespec ts;
    ts.tv_sec  = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (clock_nanosleep(CLOCK_MONOTONIC, 0, &ts, &ts) == EINTR) {}
  }
}  // namespace
  
PeriodCommandHandler::PeriodCommandHandler() : repeatPushInterval_(60){
  std::string valStr;
  CollectConfig::Instance().ConfigGet("repeat_push_interval", valStr);
  if(!absl::SimpleAtoi(valStr, &repeatPushInterval_)){
    repeatPushInterval_ = 60;
  }
}

void PeriodCommandHandler::RegisterCmdFunc(CommandCallBackFunc func) {
    Debug (" RegisterCmdFunc");
    cmdCallBack_ = func;
}

void PeriodCommandHandler::AddPeriodCommand(Command& command) {
  // Debug (" AddPeriodCommand internal cmd:{},interval:{}",command.id_,repeatPushInterval_);
  if (repeatPushInterval_ > 0) {
    std::lock_guard<std::mutex> lock(mtxOper_);
    cmdTimestamp_[&command] = GetTimestamp();
  }
}

void PeriodCommandHandler::ProcPeriodCommand(Command& command, XbrotherStatus sts) {
  
  std::lock_guard<std::mutex> lock(mtxOper_);
  if ( cmdTimestamp_.count(&command) > 0) {
    auto curTimeStamp = GetTimestamp();
    if (curTimeStamp - cmdTimestamp_[&command] >= 1000*repeatPushInterval_) {
      // auto brd = command.board_.lock();
      // Info("Repeat_PushValue:Protocol:{}, Cmd:{}, Status:{}, BeginTime{}, EndTime{}, Interval:{}", \
      //   brd->board_info_->protocol, (uint64_t)&command, (int)sts, curTimeStamp, cmdTimestamp_[&command], curTimeStamp
      //   - cmdTimestamp_[&command]);

      // 更新下个周期
      if( cmdCallBack_ != nullptr){
        cmdCallBack_(command, sts);
      } else {
        Error(" cmdCallBack_ is null");
      }
      cmdTimestamp_[&command] = curTimeStamp;
    }
  }

}

uint64_t PeriodCommandHandler::GetTimestamp() {
  auto timeNow = std::chrono::system_clock::now();
  return std::chrono::time_point_cast<std::chrono::milliseconds>(timeNow).time_since_epoch().count();
}

PingpongCommandExecutor::PingpongCommandExecutor() {
  last_log_time_ = std::chrono::steady_clock::now();
  isFisrt_ = true;
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc([this](Command &command, XbrotherStatus sts) -> int {
    return PushValue(command, sts); 
  });
}

int PingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点
  std::variant<int64_t, double, std::string> result;
  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();
  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now).time_since_epoch().count();
  auto collect_time = now_ms;
  std::string ver;
  CollectConfig::Instance().ConfigGet("collect_rule", ver);
  uint8_t reason = command.reason_;

  for (auto& spot : spotList) {
    std::string valTxt;
    int valueQuality = XbrotherValueQuality::Good;
    int valueLable = XbrotherValueLable::NoLable;
    auto sts_publish = sts;
    do {
      auto brd = command.board_.lock();
      if (sts != XbrotherStatus::Normal) {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);

        if (spot->data_ms == 0) {
          //第一次采集就失败
          spot->lastValue_ = brd->break_off_value_;
        }
        result = brd->break_off_value_;
        valueQuality = XbrotherValueQuality::Invaild;
        if (ver == "new") {
          //新采集逻辑显示最后采集到的值
          result = spot->lastValue_;
          if (spot->lastValue_ != brd->break_off_value_) {
            valueQuality = XbrotherValueQuality::OldData;
          }
        }

        if( sts == XbrotherStatus::StopCollect) {
          collect_time = spot->last_collect_time;
        } else if (ver != "new") {
          spot->last_collect_time = collect_time;
        }
        // 有采集到错误，也需要记录时间，否则可能会一直不推送错误数据，不产生告警
        if (ver == "new") {
          spot->data_ms = spot->last_collect_time;
        } else {
          spot->data_ms = static_cast<uint64_t>(now_ms);
        }

        break;
      } else {
        spot->last_collect_time = collect_time;
      }

      if (size > 0 && buffer != nullptr && spot->spot_parser_->Parse(buffer, size, result)) {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        spot->lastValue_ = result;
        spot->data_ms = static_cast<uint64_t>(now_ms);
      } else {
        //解析失败,数据时间等于上一次的值
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        valueQuality = XbrotherValueQuality::Invaild;
        result = brd->break_off_value_;
        if (ver == "new") {
          //新采集逻辑显示最后采集到的值
          result = spot->lastValue_;
          if (spot->lastValue_ != brd->break_off_value_) {
            valueQuality = XbrotherValueQuality::OldData;
          }
        }
        sts_publish = XbrotherStatus::ErrorData;
      }

    } while (0);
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
    if (command.spotidToUnit_.find(spot->resource_id) != command.spotidToUnit_.end()) {
      SpotValueManager::Instance().SetResourceIdToUnit(spot->resource_id, command.spotidToUnit_[spot->resource_id]);
    }
    auto timestamp = static_cast<uint64_t>(now_ms);
    valList.emplace_back(valueQuality, spot->spot_type, valueLable, timestamp / 1000, spot->data_ms, static_cast<uint64_t>(collect_time), spot->id,
                         sts_publish, spot->resource_id, spot->standard_id, valTxt, reason, spot->value_type);
  }
  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      brdVal.reserve1 = reason;
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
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
    monotonic_sleep_ms(50);
    waitTime -= 50;
    if (auto agent = board.agent_.lock(); (agent != nullptr && agent->HasControlCommand())) {
      std::lock_guard<std::mutex> lock(mtxWaits_);
      waitQ_.push(waitTime);
      return CommandStatus::kStatusSchedOut;
    }
  }
  if (waitTime > 0) {
    monotonic_sleep_ms(waitTime);
  }
  return CommandStatus::kStatusOK;
}

int PingpongCommandExecutor::WaitThisCmd(Board& board, Command& command, uint64_t collectTimeCost) {
  // 命令采集间隔
  int cmdInterval = board.board_info_->limit_interval;
  // Debug("collectTimeCost:{}", collectTimeCost);

  if (board.status_.Value() == XbrotherStatus::StopCollect) {
    //避免所有设备暂停采集时CPU飙升
    if (cmdInterval < 50) {
      monotonic_sleep_ms(cmdInterval);
    } else {
      monotonic_sleep_ms(50);
    }
    return 0;
  }

  //采集间隔定义为采集周期，包含传输时间,优化串口设备的采集周期
  // if (collectTimeCost > cmdInterval) {
  //   return 0;
  // }
  // if (collectTimeCost > 0 && collectTimeCost < cmdInterval) {
  //   cmdInterval -= collectTimeCost;
  // }

  //只有读命令才按命令间隔进行延时
  if (command.command_type_ == CommandType::ReadCommand) {
    while (cmdInterval > 50) {
      monotonic_sleep_ms(50);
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
      monotonic_sleep_ms(cmdInterval);
    }
  }
  return 0;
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
      // std::this_thread::sleep_for(std::chrono::milliseconds(50));
      return CommandStatus::kStatusStop;
    }
  }
  BoardMetric boardMetric;
  boardMetric.resource_id_ = board->board_info_->resource_id;
  OrderMetric orderMetric;
  orderMetric.id_ = command.id_;
  MetricManager::Instance().GetMetric(
      boardMetric.resource_id_, orderMetric.id_, boardMetric, orderMetric);
  if (board->send_collect_num_ == 0){
    auto board_begin_timestamp = std::chrono::steady_clock::now();
    boardMetric.board_collect_begin_ = std::chrono::duration_cast<std::chrono::milliseconds>(board_begin_timestamp.time_since_epoch()).count();
  }
  command.forceExec_ = false;  //做完一次采集，就将强制执行清空
  //使用了RAII 特性，函数返回前统一作下延时
  // defer _{nullptr, [&](auto&&) { WaitThisCmd(*board, command); }};

  if (command.retryNum_ >= board->status_.CfgNum_) {
    command.retryNum_ = 0;
  }
  if (command.retryNum_ < 0) {
    command.retryNum_ = 0;
  }
  command.retryNum_++;

  command.request_->pack();
  command.response_->buf.clear();
  int flushRc = transfer.Flush();
  //Flush 中若发生 Close（如 read 到 EOF），socket 已被销毁，连接级累计计数应清零，
  //避免把上个连接的累计算进新连接的 LimitOut 判断
  if (flushRc == xbrother::transfer::kTransferSendClosed) {
    command.retryNum_ = 0;
  }
  // Use steady_clock for elapsed-time math: system_clock is NOT monotonic and
  // a wall-clock jump (e.g. cron-driven `ntpdate -b`) can otherwise make
  // begin/end deltas underflow and propagate huge timeouts downstream.
  auto begin_timestamp = std::chrono::steady_clock::now();
  if (board->send_collect_num_ == 0){
    auto board_begin_timestamp = std::chrono::steady_clock::now();
    boardMetric.board_collect_begin_ = std::chrono::duration_cast<std::chrono::milliseconds>(board_begin_timestamp.time_since_epoch()).count();
  } 
  int rc = transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());

  std::string pkgTxtReq = fmt::format("{:02X}", fmt::join(command.request_->buf, " "));
  OpTrace("brd:{} cmdID:{} Trace Send Buff:{}", board->board_info_->resource_id, command.id_, pkgTxtReq);
  if (command.command_type_ == CommandType::WriteCommand) {
    Info("{} control send buff:{} parseResult:{}", board->board_info_->resource_id, pkgTxtReq);
  }

  command.request_->timestamp = std::chrono::system_clock::now();
  if (rc <= 0) {
    //Send 显式告知 socket 已被 Close，连接级累计计数应该清零
    if (rc == xbrother::transfer::kTransferSendClosed) command.retryNum_ = 0;
    auto current_time = std::chrono::steady_clock::now();
    auto time_elapsed = current_time - last_log_time_;
    if (isFisrt_ || time_elapsed >= std::chrono::hours(1)) {
      if (isFisrt_) {
        isFisrt_ = false;
      }
      last_log_time_ = std::chrono::steady_clock::now();
      std::string pkgTxtReq =
          fmt::format("{:02X}", fmt::join(command.request_->buf, " "));
      ComError("brd:{} cmd:{} Send:{} failed", board->board_info_->resource_id,
               command.id_, pkgTxtReq);
    }
    boardMetric.other_error_count_++;
    orderMetric.other_error_count_++;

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
      auto board_end_timestamp = std::chrono::steady_clock::now();
      uint64_t internal_one_whole = std::chrono::duration_cast<std::chrono::milliseconds>(board_end_timestamp.time_since_epoch()).count() - boardMetric.board_collect_begin_;
      boardMetric.colloct_whole_interval_sum_ += internal_one_whole;
      boardMetric.average_collect_interval_ = boardMetric.colloct_whole_interval_sum_ /  boardMetric.colloct_whole_times_;
      if (internal_one_whole > boardMetric.max_collect_interval_ ||  boardMetric.max_collect_interval_ == 0) {
        boardMetric.max_collect_interval_ = internal_one_whole;
      }
      if (internal_one_whole < boardMetric.min_collect_interval_ || boardMetric.min_collect_interval_ == 0) {
        boardMetric.min_collect_interval_ = internal_one_whole;
      }
    }
    auto end_timestamp = std::chrono::steady_clock::now();
    uint64_t send_interval =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            end_timestamp.time_since_epoch())
            .count() -
        std::chrono::duration_cast<std::chrono::milliseconds>(
            begin_timestamp.time_since_epoch())
            .count();
    orderMetric.sum_send_interval_ += send_interval;
    if (orderMetric.max_send_interval_ < static_cast<uint64_t>(send_interval)) {
      orderMetric.max_send_interval_ = send_interval;
    }
    if (orderMetric.min_send_interval_ == 0 ||
      static_cast<uint64_t>(send_interval) < orderMetric.min_send_interval_) {
      orderMetric.min_send_interval_ = send_interval;
    }
    boardMetric.sum_count_++;
    orderMetric.sum_count_++;

    orderMetric.average_send_interval_ =
        (orderMetric.max_send_interval_ + orderMetric.min_send_interval_) / 2;
    orderMetric.last_collect_time_ =
        std::chrono::duration_cast<std::chrono::seconds>(
            command.request_->timestamp.time_since_epoch())
            .count();
    MetricManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusSendFail;
  }
  bool firstRcv = true;

  char buffer[4096];
  command.response_->buf.clear();
  int parseResult = 0;
  //收包不全时的重试次数,防止死循环
  // Use steady_clock; wall-clock jumps must NOT corrupt this elapsed-time math.
  begin_timestamp = std::chrono::steady_clock::now();
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，收到数据后根据剩余数据量动态调整超时(兼容大包协议如LECS)
    int tmo = -1;
    if (!firstRcv) {
      int remaining = command.response_->totalLen_ - (int)command.response_->buf.size();
      tmo = (remaining > 1024) ? 3000 : 1500;
    }
    int sz = transfer.Recv(buffer, 4096, tmo);
    if(-2 == sz){
      return CommandStatus::kStatusCancel;
    }
    if (sz <= 0) {
      break;
    }

    if(true == firstRcv){
      command.response_->timestamp = std::chrono::system_clock::now();
    }
    firstRcv = false;

    int length = command.response_->buf.size();
    command.response_->buf.resize(sz + length);
    std::memcpy(&command.response_->buf[length], buffer, sz);

    // >0 代表解析成功，=0 代表数据包还未收全  <0 代表解析失败
    parseResult = command.response_->unpack();
    if (parseResult > 0) {
      break;
    }
    if (parseResult < 0) {
      break;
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
    auto board_end_timestamp = std::chrono::steady_clock::now();
    uint64_t internal_one_whole = std::chrono::duration_cast<std::chrono::milliseconds>(board_end_timestamp.time_since_epoch()).count() - boardMetric.board_collect_begin_;
    boardMetric.colloct_whole_interval_sum_ += internal_one_whole;
    boardMetric.average_collect_interval_ = boardMetric.colloct_whole_interval_sum_ /  boardMetric.colloct_whole_times_;
    if (internal_one_whole > boardMetric.max_collect_interval_ ||  boardMetric.max_collect_interval_ == 0) {
      boardMetric.max_collect_interval_ = internal_one_whole;
    }
    if (internal_one_whole < boardMetric.min_collect_interval_ || boardMetric.min_collect_interval_ == 0) {
      boardMetric.min_collect_interval_ = internal_one_whole;
    }
  }
  auto end_timestamp = std::chrono::steady_clock::now();
  uint64_t send_interval =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          end_timestamp.time_since_epoch())
          .count() -
      std::chrono::duration_cast<std::chrono::milliseconds>(
          begin_timestamp.time_since_epoch())
          .count();
  orderMetric.sum_send_interval_ += send_interval;
  if (orderMetric.max_send_interval_ < static_cast<uint64_t>(send_interval)) {
    orderMetric.max_send_interval_ = send_interval;
  }
  if (orderMetric.min_send_interval_ == 0 ||
    static_cast<uint64_t>(send_interval) < orderMetric.min_send_interval_) {
    orderMetric.min_send_interval_ = send_interval;
  }
  boardMetric.sum_count_++;
  orderMetric.sum_count_++;

  orderMetric.average_send_interval_ =
      (orderMetric.max_send_interval_ + orderMetric.min_send_interval_) / 2;

  std::string pkgTxtResp = fmt::format("{:02X}", fmt::join(command.response_->buf, " "));
  OpTrace("brd:{} cmdID:{} Trace Recv Buff:{}", board->board_info_->resource_id, command.id_, pkgTxtResp);
  if (command.command_type_ == CommandType::WriteCommand) {
    Info("{} control recv buff:{} parseResult:{}", board->board_info_->resource_id, pkgTxtResp, parseResult);
  }

  orderMetric.last_collect_time_ =
      std::chrono::duration_cast<std::chrono::seconds>(
          command.request_->timestamp.time_since_epoch())
          .count();
  if (parseResult <= 0) {
    auto current_time = std::chrono::steady_clock::now();
    auto time_elapsed = current_time - last_log_time_;
    if (isFisrt_ || time_elapsed >= std::chrono::hours(1)) {
      if (isFisrt_) {
        isFisrt_ = false;
      }
      last_log_time_ = std::chrono::steady_clock::now();
      ComError("brd:{} cmdID:{}  Send: {}  brd:{} cmdID:{}  Recv:{}",
               board->board_info_->resource_id, command.id_, pkgTxtReq,
               board->board_info_->resource_id, command.id_, pkgTxtResp);
    }
    // send_interval has been clamped to >=0 above; cap to INT_MAX for the
    // (size_t)len + (int)tmo_ms ABI of ITransfer::Recv.
    int tmo_ms_cap = static_cast<int>(
      std::min<int64_t>(send_interval, static_cast<int64_t>(INT_MAX)));
    int sz = transfer.Recv(nullptr, 2048, send_interval);
    auto time = std::chrono::round<std::chrono::milliseconds>(command.request_->timestamp);
    auto milli = (time.time_since_epoch() % std::chrono::seconds(1)).count();
    std::string timestamp_str = fmt::format("{:%H:%M:%S}.{:03}", time, milli);

    if (command.response_->buf.size() > 0) {
      //打印错误的报文
      if (parseResult == 0) {
        boardMetric.not_enough_count_++;
        orderMetric.not_enough_count_++;
      } else {
        boardMetric.bits_error_count_++;
        orderMetric.bits_error_count_++;
      }
      MetricManager::Instance().AddMetric(boardMetric, orderMetric);
      if (command.xStsPrev_ == XbrotherStatus::Normal || command.xStsPrev_ == XbrotherStatus::UnKown) {
        Error("brd:{} id:{} parseRst:{} msg:{} cmd_sts:{}", board->board_info_->resource_id, command.id_, parseResult, command.response_->errMsg_, command.xSts_);
        Error("brd:{} id:{}  Send: {} time:{}  brd:{} id:{}  Recv:{}",
                 board->board_info_->resource_id, command.id_, pkgTxtReq, timestamp_str,
                 board->board_info_->resource_id, command.id_, pkgTxtResp);
      }
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    if (command.xStsPrev_ == XbrotherStatus::Normal || command.xStsPrev_ == XbrotherStatus::UnKown) {
      Error("brd:{} id:{} norsp Send:{} tm:{} cmd_sts:{}",
            board->board_info_->resource_id, command.id_, pkgTxtReq, timestamp_str, command.xSts_);
    }
    boardMetric.no_response_count_++;
    orderMetric.no_response_count_++;
    MetricManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusNoResponse;  //没有回包
  }
  MetricManager::Instance().AddMetric(boardMetric, orderMetric);
  //解析测点
  isFisrt_ = true;
  return CommandStatus::kStatusOK;
}

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  uint64_t collectTimeCost = 0;  //传输耗时+处理耗时
  auto timeStart = std::chrono::system_clock::now();
  Command& command = dynamic_cast<Command&>(cmd);
  auto brd = command.board_.lock();
  int cmdSts;
  // int retry_times = (brd->retry_times_ <= 0) ? 1 : brd->retry_times_;
  int retry_times = (brd->status_.CfgNum_ <= 0) ? 1 : brd->status_.CfgNum_;
  for (int i = 0; (i < retry_times) && (brd->write_commands_.size() == 0 || i == 0); ++i) {
    auto timeStart1 = std::chrono::system_clock::now();
    try
    {
      cmdSts = Do(cmd, transfer);
      if(CommandStatus::kStatusCancel == cmdSts){
        Info("board {}, cmd {} recv signal to exit", brd->board_info_->resource_id, command.id_);
        cmdSts = CommandStatus::kStatusNoResponse;
        break;
      }
      brd->last_command_id_ = command.id_;
      // if (command.retryNum_ >= brd->retry_times_ && ((cmdSts & 0xf0) == 0x10)) {
      if (command.retryNum_ >= retry_times && ((cmdSts & 0xf0) == 0x10)) {
        cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
      }
    } catch (const std::exception& e) {
      Error("exec cath exception {}, board {}, cmd {}", e.what(), brd->board_info_->resource_id, command.id_);
      cmdSts = cmdSts | CommandStatus::kStatusSendFail;
      i = retry_times - 1;
    } catch(...) {
      Error("exec cath exception, board {}, cmd {}", brd->board_info_->resource_id, command.id_);
      cmdSts = cmdSts | CommandStatus::kStatusSendFail;
      i = retry_times - 1;
    }
    command.Notify(cmdSts);
    if (brd->status_.Value() != XbrotherStatus::StopCollect) {
      if (cmdSts == CommandStatus::kStatusOK) {
        command.reason_ = XbrotherComReason::OK;
        command.retryNum_ = 0;
        PushValue(command, XbrotherStatus::Normal);  //正常数据
        break;
      } else if ((cmdSts & 0xff00) ==
                 CommandStatus::kStatusLimitOut) {  //重试超限
        // if (brd->retry_times_ > 1) {
        if (retry_times > 1) {
          transfer.Close();
          if (command.xStsPrev_ == XbrotherStatus::Normal || command.xStsPrev_ == XbrotherStatus::UnKown) {
            Error(
                "brd:{} cmd:{} try:{} out limit cmdSts:{} close <->",
                brd->board_info_->resource_id, command.id_,
                retry_times, cmdSts);
          }
          command.retryNum_ = 0;
        }

        if (cmdSts & 0xf0 == CommandStatus::kStatusResponseErr) {
          command.reason_ = XbrotherComReason::CheckError;
          PushValue(command, XbrotherStatus::ErrorData);  //回包错误
        } else {
          command.reason_ = XbrotherComReason::NoResponse;
          PushValue(command,
                    XbrotherStatus::CommunicationError);  //无回包或者发送失败
        }
      }
    } else {
      // 测试连接是在 XbrotherStatus::StopCollect 状态下，不需要推送数据
      break;
    }
    if (i < retry_times - 1) {
      brd->status_.SetCommandState(brd->board_info_->resource_id, command);
      // auto timeEnd1 = std::chrono::system_clock::now();
      // auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(
      //     timeEnd1 - timeStart1);
      // collectTimeCost = diff.count();
      // 执行返回处休眠采集间隔
      WaitThisCmd(*brd, command, collectTimeCost);
    }
  }
  command.Notify(cmdSts);
  command.DO(cmdSts);  //这个是关键步骤，用于Command自定义执行流程。参考assets驱动实现

  if ((cmdSts & 0xff) == 0) {
    command.xSts_ = XbrotherStatus::Normal;
    command.reason_ = XbrotherComReason::OK;
  } else if ((cmdSts & 0xff) == CommandStatus::kStatusStop) {
    command.xSts_ = XbrotherStatus::StopCollect;
  } else if ((cmdSts & 0x0100) == CommandStatus::kStatusLimitOut) {
    command.xSts_ = XbrotherStatus::CommunicationError;
    command.reason_ = XbrotherComReason::NoResponse;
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
  // auto timeEnd = std::chrono::system_clock::now();
  // auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(timeEnd - timeStart);
  // collectTimeCost = diff.count();
  //执行返回处休眠采集间隔
  // if(CommandStatus::kStatusLimitOut == (cmdSts & 0xff00)){
  //   collectTimeCost = 0;
  // }
  WaitThisCmd(*brd, command, collectTimeCost);
  return cmdSts;
}
