#include "http_command_executor.h"

#include <board.h>
//#include <log/log.h>
#include <config/collect_config.h>
#include <spdlog/fmt/fmt.h>

#include <cinatra.hpp>
#include <cstring>
#include <functional>

#include "command_log.h"
#include "log/log.h"
#include "protocol/http_command.h"
#include "spot_value_manager.h"

using defer = std::shared_ptr<void>;
HttpCommandExecutor::HttpCommandExecutor() {
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc([this](Command &command, XbrotherStatus sts) -> int {
    return PushValue(command, sts); 
  });
}

int HttpCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
  std::vector<SpotValue> valList;

  auto& spotList = command.spots_;
  if (spotList.size() < 1) return 0;                                 //此命令无测点数据
  auto httpCmd = dynamic_cast<HttpCommand*>(&command);
  if (command.command_type_ == CommandType::WriteCommand) return 0;  //写命令不推送测点

  std::variant<int64_t, double, std::string> result;
  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();
  bool parseFailed = false;

  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now).time_since_epoch().count();
  std::string ver;
  CollectConfig::Instance().ConfigGet("collect_rule", ver);
  auto sts_publish = sts;
  uint8_t reason = command.reason_;
  for (auto& spot : spotList) {
    int valueQuality = XbrotherValueQuality::Good;
    int valueLable = XbrotherValueLable::NoLable;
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
        parseFailed = true;
        break;
      }
      auto spotParse = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);
      if (spotParse != nullptr) {
        spotParse->RecaculateParam(0, size);
      }
      httpCmd->UpdateReqParams(spot->resource_id, buffer, size);
      if (spot->spot_parser_->Parse(buffer, size, result)) {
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
        parseFailed = true;
      }
    } while (0);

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
    valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, valTxt,
                         sts, std::time(nullptr), reason);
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
  if (parseFailed) {
    std::string resp(command.response_->buf.begin(), command.response_->buf.end());
    Error("brd:{}  ErrResp:{}", command.board_.lock()->board_info_->resource_id, resp);
  }

  return 0;
}

int HttpCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  HttpCommand& command = dynamic_cast<HttpCommand&>(cmd);
  auto brd = command.board_.lock();
  int cmdSts = Do(cmd, transfer);
  if (command.retryNum_ >= brd->retry_times_ && ((cmdSts & 0xf0) == 0x10)) {
    cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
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

CommandStatus HttpCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  HttpCommand& command = dynamic_cast<HttpCommand&>(cmd);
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

    // board 停止采集
    if ((boardSts == XbrotherStatus::StopCollect) && (command.forceExec_ == false)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      return CommandStatus::kStatusStop;
    }
  }
  command.forceExec_ = false;

  //使用了RAII 特性，函数返回前统一作下延时
  defer _{nullptr, [&](auto&&) {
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

  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = 0;
  }
  if (command.retryNum_ < 0) {
    command.retryNum_ = 0;
  }
  command.retryNum_++;
  //构建http client
  command.request_->pack();
  auto cli = cinatra::client_factory::instance().new_client();
  std::string req;
  req.assign(command.request_->buf.begin(), command.request_->buf.end());

  // 判断是否req是否超时  resq是否有效
  BoardMetric boardMetric;
  boardMetric.resource_id_ = board->board_info_->resource_id;
  OrderMetric orderMetric;
  orderMetric.id_ = command.id_;
  SpotValueManager::Instance().GetMetric(
      boardMetric.resource_id_, orderMetric.id_, boardMetric, orderMetric);

  auto begin_timestamp = std::chrono::system_clock::now();
  cinatra::response_data resp;
  if (command.command_type_ == ReadCommand) {
    resp = cli->get(req, 30);
  } else {
    auto httpCmd = dynamic_cast<HttpCommand*>(&command);
    if (httpCmd->GetReqMethod() == HttpType::TGet) {
      resp = cli->get(req, 30);
    } else {
      auto requst = std::dynamic_pointer_cast<HttpRequestPacket>(command.request_);
      resp = cli->post(req, requst->body_, 30);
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
  orderMetric.last_collect_time_ =
      std::chrono::duration_cast<std::chrono::seconds>(
          command.request_->timestamp.time_since_epoch())
          .count();
  if (resp.status != 200) {
    Debug("Http request: %s\nresp.status: %d", req, resp.status);
    cli->close();
    boardMetric.no_response_count_++;
    orderMetric.no_response_count_++;
    SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusNoResponse;
  } else if (resp.resp_body.size() == 0) {
    Debug("Http request(no resp): %s", req);
    cli->close();
    boardMetric.no_response_count_++;
    orderMetric.no_response_count_++;
    SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusResponseErr;
  }

  command.response_->buf.clear();
  command.response_->timestamp = std::chrono::system_clock::now();

  command.response_->buf.resize(resp.resp_body.size());
  command.response_->buf.assign(resp.resp_body.begin(), resp.resp_body.end());

  //解析测点
  int parseResult = command.response_->unpack();
  if (parseResult < 0) {
    boardMetric.other_error_count_++;
    orderMetric.other_error_count_++;
    SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusResponseErr;
  }

  PushValue(command, XbrotherStatus::Normal);
  cli->close();
  SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
  return CommandStatus::kStatusOK;
}