#include "universe_command_executor.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <board.h>
#include <config/collect_config.h>
#include <spdlog/fmt/fmt.h>
#include <stdlib.h>

#include <cstring>
#include <functional>
#include <string_view>

#include "command_log.h"
#include "log/log.h"
#include "protocol/universe_command.h"
#include "spot_value_manager.h"
using defer = std::shared_ptr<void>;
UniverseCommandExecutor::UniverseCommandExecutor(const std::string& luaFile) {
  luafile_ = luaFile;
  runtime = new RuntimeLua;
  runtime->LoadFile(luaFile);
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc([this](Command& command, XbrotherStatus sts) -> int {
    return PushValue(command, sts);
  });
}

int UniverseCommandExecutor::PushValue(Command& cmd, XbrotherStatus sts) {
  UniverseCommand& command = dynamic_cast<UniverseCommand&>(cmd);
  std::vector<SpotValue> valList;
  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点
  int luaSts = -1;
  std::string defaultLuaVal = "";
  if (true == command.retArgs.has_value()) {
    luaSts = command.retArgs->get_or("sts", -1);
    defaultLuaVal = command.retArgs->get_or<std::string>("Xall", "");  //全量测点赋初值
  }
  if (luaSts == 0) return 0;  // LUA没接受到数据
  std::variant<int64_t, double, std::string> result;
  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();

  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now).time_since_epoch().count();
  auto collect_time = now_ms;
  uint8_t reason = command.reason_;
  for (auto& spot : spotList) {
    bool pushSpot = true;
    if (sts == XbrotherStatus::Normal) {
      auto spotMapID = command.spotCmdMap_[spot->resource_id];

      if (spotMapID.empty()) {
        //按偏移量进行计算
        if (spot->spot_parser_->Parse(buffer, size, result)) {
          std::lock_guard<std::mutex> lock(spot->mtxVal_);
          spot->lastValue_ = result;
        }
      } else {
        switch (spot->value_type) {
          case XbrotherValueType::VInt: {
            auto intLuaVal = command.retArgs->get<sol::optional<int>>(spotMapID);
            if (intLuaVal.has_value()) {
              result = (int64_t)intLuaVal.value();
            } else {
              auto strLuaVal = command.retArgs->get<sol::optional<std::string>>(spotMapID);
              if (strLuaVal.has_value()) {
                spot->spot_parser_->Parse((unsigned char*)strLuaVal.value().data(), size, result);
              } else {
                if (defaultLuaVal.empty()) {
                  pushSpot = false;
                } else {
                  result = (int64_t)std::stoi(defaultLuaVal);
                }
              }
            }
            break;
          }
          case XbrotherValueType::VFloat: {
            auto floatLuaVal = command.retArgs->get<sol::optional<float>>(spotMapID);
            if (floatLuaVal.has_value()) {
              result = (double)floatLuaVal.value();
            } else {
              auto strLuaVal = command.retArgs->get<sol::optional<std::string>>(spotMapID);
              if (strLuaVal.has_value()) {
                spot->spot_parser_->Parse((unsigned char*)strLuaVal.value().data(), size, result);
              } else {
                if (defaultLuaVal.empty()) {
                  pushSpot = false;
                } else {
                  result = std::stod(defaultLuaVal);
                }
              }
            }
            break;
          }
          default: {
            auto strLuaVal = command.retArgs->get<sol::optional<std::string>>(spotMapID);
            if (strLuaVal.has_value()) {
              result = strLuaVal.value();
            } else {
              if (defaultLuaVal.empty()) {
                pushSpot = false;
              } else {
                result = defaultLuaVal;
              }
            }
          }
        }
      }
      spot->data_ms = static_cast<uint64_t>(now_ms);
      spot->last_collect_time = static_cast<uint64_t>(now_ms);
    } else {
      pushSpot = true;
    }

    if (pushSpot) {
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      int valueQuality = XbrotherValueQuality::Good;
      int valueLable = XbrotherValueLable::NoLable;
      std::string valTxt;

      auto brd = command.board_.lock();
      if (sts != XbrotherStatus::Normal) {
        if (spot->data_ms == 0) {
          //第一次采集就失败
          spot->lastValue_ = brd->break_off_value_;
        }
        result = brd->break_off_value_;
        valueQuality = XbrotherValueQuality::Invaild;
        std::string ver;
        CollectConfig::Instance().ConfigGet("collect_rule", ver);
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
        if (ver == "new") {
          spot->data_ms = spot->last_collect_time;
        } else {
          spot->data_ms = static_cast<uint64_t>(now_ms);
        }
      } else {
        spot->lastValue_ = result;
      }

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
      valList.emplace_back(
          valueQuality, spot->spot_type, valueLable, timestamp / 1000,
          spot->data_ms, static_cast<uint64_t>(collect_time), spot->id, sts,
          spot->resource_id, spot->standard_id, valTxt, reason);
    }
  }
  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      brdVal.time_ms = brdVal.timestamp * 1000;
      brdVal.reserve1 = reason;
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
    }
  }

  return 0;
}

int UniverseCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  auto brd = command.board_.lock();
  int cmdSts;
  try
  {
    cmdSts = Do(cmd, transfer);
    brd->last_command_id_ = command.id_;
    if (command.retryNum_ >= brd->retry_times_ && ((cmdSts & 0xf0) == 0x10)) {
      cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
    }
  } catch(const std::exception& e) {
    if (runtime != nullptr) {
      delete runtime;
      runtime = new RuntimeLua;
      runtime->LoadFile(luafile_);
    }
    Error("exec cath exception {}, board {}, cmd {}", e.what(), brd->board_info_->resource_id, command.id_);
    cmdSts = cmdSts | CommandStatus::kStatusSendFail;
    if (command.retryNum_ >= brd->retry_times_) {
    command.retryNum_ = 0;
    }
    if (command.retryNum_ < 0) {
      command.retryNum_ = 0;
    }
    command.retryNum_++;
  } catch (...) {
    if (runtime != nullptr) {
      delete runtime;
      runtime = new RuntimeLua;
      runtime->LoadFile(luafile_);
    }
    Error("exec cath exception, board {}, cmd {}", brd->board_info_->resource_id, command.id_);
    cmdSts = cmdSts | CommandStatus::kStatusSendFail;
    if (command.retryNum_ >= brd->retry_times_) {
      command.retryNum_ = 0;
    }
    if (command.retryNum_ < 0) {
      command.retryNum_ = 0;
    }
    command.retryNum_++;
  }
  if (brd->status_.Value() != XbrotherStatus::StopCollect) {
    if (cmdSts == CommandStatus::kStatusOK) {
      command.reason_ = XbrotherComReason::OK;
      command.retryNum_ = 0;
      PushValue(command, XbrotherStatus::Normal);                      //正常数据
    } else if ((cmdSts & 0xff00) == CommandStatus::kStatusLimitOut) {  //重试超限
      if (brd->retry_times_ > 1) {
        Error("brd:{} cmd:{} ExecTimes LimitOut,command.retryNum_ :{}>=reach retryTimes:{}", brd->board_info_->resource_id, command.id_, command.retryNum_,
              brd->retry_times_);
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
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  return cmdSts;
}

CommandStatus UniverseCommandExecutor::WaitPrevCmd(Board& board) {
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

int UniverseCommandExecutor::WaitThisCmd(Board& board, Command& command) {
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
    auto ret = WaitPrevCmd(*board);
    if (ret != CommandStatus::kStatusOK) return ret;

    // board 停止采集
    if ((boardSts == XbrotherStatus::StopCollect) && (command.forceExec_ == false)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      //停采应该关闭transfer
      if (transfer.IsConnected())
        transfer.Close();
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

  //执行LUA
  runtime->SetTransfer(&transfer);
  runtime->SetWriteCallback([&](std::string res) -> int {
    command.request_->buf.clear();
    if (res.size() > 0) {
      command.request_->buf.resize(res.size());
      std::memcpy(&command.request_->buf[0], res.data(), res.size());
    }
    return 0;
  });
  auto& flows = command.Flows();
  int msgLen = 0;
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
  for (auto& flow : flows) {
    try {
      command.request_->timestamp = std::chrono::system_clock::now();
      command.retArgs = flow->DO(*runtime);
      command.response_->timestamp = std::chrono::system_clock::now();
    } catch (const std::exception& e) {
      if (runtime != nullptr) {
        delete runtime;
        runtime = new RuntimeLua;
        runtime->LoadFile(luafile_);
      }
      Error("flow catch exptr board:{}:{}", command.board_.lock()->board_info_->resource_id, e.what());
      break;
    } catch (...) {
      if (runtime != nullptr) {
        delete runtime;
        runtime = new RuntimeLua;
        runtime->LoadFile(luafile_);
      }
      Error("flow catch exptr board:{}", command.board_.lock()->board_info_->resource_id);
    }

    if (command.retArgs.has_value()) {
      int sts = command.retArgs->get_or("sts", -1);

      if (sts == 0) continue;
      msgLen = sts;
      std::string rsp = command.retArgs->get_or<std::string>("rsp", "");
      command.response_->buf.clear();
      if (rsp.size() > 0) {
        command.response_->buf.resize(rsp.size());
        std::memcpy(&command.response_->buf[0], rsp.data(), rsp.size());
      }
    }
    break;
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
    boardMetric.colloct_whole_interval_sum_ += internal_one_whole;
    boardMetric.average_collect_interval_ = boardMetric.colloct_whole_interval_sum_ /  boardMetric.colloct_whole_times_;
    if (internal_one_whole > boardMetric.max_collect_interval_ ||  boardMetric.max_collect_interval_ == 0) {
      boardMetric.max_collect_interval_ = internal_one_whole;
    }
    if (internal_one_whole < boardMetric.min_collect_interval_ || boardMetric.min_collect_interval_ == 0) {
      boardMetric.min_collect_interval_ = internal_one_whole;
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
  boardMetric.sum_count_++;
  orderMetric.sum_count_++;

  orderMetric.average_send_interval_ =
      (orderMetric.max_send_interval_ + orderMetric.min_send_interval_) / 2;
  orderMetric.last_collect_time_ =
      std::chrono::duration_cast<std::chrono::seconds>(
          command.request_->timestamp.time_since_epoch())
          .count();
  //msgLen=0  等价sts=0 不推送任何值
  if (msgLen < 0) {
    if (command.retryNum_ >= board->retry_times_) {  //重试次数超限,推送这批数据的状态

      if (command.response_->buf.size() <= 0) {
        PushValue(command, XbrotherStatus::CommunicationError);
      } else {
        PushValue(command, XbrotherStatus::ErrorData);
      }
    }

    if (command.response_->buf.size() > 0) {
      boardMetric.check_error_count_++;
      orderMetric.check_error_count_++;
      MetricManager::Instance().AddMetric(boardMetric, orderMetric);
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    boardMetric.no_response_count_++;
    orderMetric.no_response_count_++;
    MetricManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusNoResponse;  //没有回包
  }
  MetricManager::Instance().AddMetric(boardMetric, orderMetric);
  //解析测点
  return CommandStatus::kStatusOK;
}
