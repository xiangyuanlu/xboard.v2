#include "snmp_command_executor.h"

#include <absl/strings/strip.h>
#include <board.h>
#include <config/collect_config.h>
//#include <fmt/core.h>
#include <libsnmp.h>
#include <spdlog/fmt/fmt.h>

#include <functional>
#include <string_view>

#include "command_log.h"
#include "log/log.h"
#include "protocol/snmp_command.h"
#include "snmp_value_parser.h"
#include "snmp_pp/auth_priv.h"
#include "snmp_pp/collect.h"
#include "snmp_pp/notifyqueue.h"
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/snmpmsg.h"
#include "snmp_pp/uxsnmp.h"
#include "spot_value_manager.h"
#ifdef SNMP_PP_NAMESPACE
using namespace Snmp_pp;
#endif
#include <regex>
#include <string>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>

static bool is_valid_time(const std::string &s)
{
  // HH can be 0-9 or 00-23
  // Optional milliseconds: .00 to .999
  static const std::regex pattern(
      R"(^([0-9]|0[0-9]|1[0-9]|2[0-3]):([0-5][0-9]):([0-5][0-9])(\.[0-9]{1,3})?$)");
  return std::regex_match(s, pattern);
}

static double time_to_hours(const std::string &time_str)
{
  int hours, minutes, seconds;
  char colon1, colon2;

  std::istringstream iss(time_str);
  if (!(iss >> hours >> colon1 >> minutes >> colon2 >> seconds) ||
      colon1 != ':' || colon2 != ':')
  {
    throw std::invalid_argument("Invalid time format, expected HH:MM:SS");
  }

  double total_hours = hours + minutes / 60.0 + seconds / 3600.0;
  return std::round(total_hours * 100.0) / 100.0; // round to 2 decimal places
}



using defer = std::shared_ptr<void>;

SnmpPingpongCommandExecutor::SnmpPingpongCommandExecutor() {
  last_log_time_ = std::chrono::steady_clock::now();
  isFisrt_ = true;
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc(
      [this](Command& command, XbrotherStatus sts) -> int {
        return PushValue(command, sts);
      });
}

int SnmpPingpongCommandExecutor::PushValue(Command& command,
                                           XbrotherStatus sts) {
  static int spc = 0;
  static int tbe = std::time(0);
  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now)
                    .time_since_epoch()
                    .count();
  auto collect_time = now_ms;
  std::vector<SpotValue> valList;

  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();

  SnmpMessage snmpmsg;
  int st_msg = snmpmsg.load(buffer, size);

  Pdu pdu;  // construct a Pdu object
  snmp_version version;
  OctetStr community;
  int st_pdu = snmpmsg.unload(pdu, community, version);

  SnmpCommand& snmpCmd = dynamic_cast<SnmpCommand&>(command);
  Vb vb;
  int pdu_count = pdu.get_vb_count();

  std::string valTxt;
  int valueQuality = XbrotherValueQuality::Good;
  int valueLable = XbrotherValueLable::NoLable;
  std::string ver;
  CollectConfig::Instance().ConfigGet("collect_rule", ver);
  uint8_t reason = command.reason_;
  //如果解析失败，包括未收到包，收包解析错误。
  if (st_msg != SNMP_CLASS_SUCCESS || st_pdu != SNMP_CLASS_SUCCESS ||
      0 >= pdu_count || sts == XbrotherStatus::StopCollect) {
    auto& spotList = command.spots_;
    if (spotList.size() < 1) return 0;
    std::variant<int64_t, double, std::string> result;
    //如果snmp协议解析失败，就属于通信错误，此时无法从buf中解析出测点的值
    if (XbrotherStatus::Normal == sts) sts = XbrotherStatus::CommunicationError;
    auto brd = command.board_.lock();
    if (brd == nullptr) {
      Error("snmp PushValue failed, board expired cmd:{} sts:{}", command.id_, sts);
      return 0;
    }
    for (auto& spot : spotList) {
      std::lock_guard<std::mutex> lock(spot->mtxVal_);

      //第一次采就中断的情况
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

      if (sts == XbrotherStatus::StopCollect) {
        collect_time = spot->last_collect_time;
      } else if (ver != "new") {
        spot->last_collect_time = collect_time;
      }

      if (ver == "new") {
        spot->data_ms = spot->last_collect_time;
      } else {
        spot->data_ms = static_cast<uint64_t>(now_ms);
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
      if (command.spotidToUnit_.find(spot->resource_id) != command.spotidToUnit_.end()) {
        SpotValueManager::Instance().SetResourceIdToUnit(spot->resource_id, command.spotidToUnit_[spot->resource_id]);
      }
      auto timestamp = static_cast<uint64_t>(now_ms);
      valList.emplace_back(
          valueQuality, spot->spot_type, valueLable, timestamp / 1000,
          spot->data_ms, static_cast<uint64_t>(collect_time), spot->id, sts,
          spot->resource_id, spot->standard_id, valTxt, reason, spot->value_type);
    }
  } else {
    for (int i = 0; i < pdu.get_vb_count(); i++) {
      pdu.get_vb(vb, i);
      auto val_str = vb.get_printable_value();
      const bool value_is_null = (vb.get_syntax() == sNMP_SYNTAX_NULL);
      Oid oid_rsp;
      vb.get_oid(oid_rsp);
      auto oid = oid_rsp.get_printable();

      //如果是写命令，snmp应该将写指令的内容返回，以此判断写指令是否执行成功
      if (command.command_type_ == CommandType::WriteCommand) {
        // std::cout << "write response oid:" >> oid_tripsuf << "  cur_val:" <<
        // val_str << std::endl;
        return 0;
      }
      auto fillingSpot = [&](std::shared_ptr<Spot> spot,bool reg_spot) {
        auto spot_status = sts;
        spot->last_collect_time = collect_time;
        auto val_type = spot->value_type;
        std::variant<int64_t, double, std::string> result = val_str;
        std::string tmp_val = val_str;
        bool value_valid = true;
        if(false == tmp_val.empty()){
        switch (val_type) {
          case XbrotherValueType::VInt: {
            int64_t int_value = 0;
            if (ParseSnmpIntegerValue(tmp_val, int_value)) {
              result = int_value;
            } else {
              value_valid = false;
              spot_status = XbrotherStatus::CommunicationError;
              Error("snmp integer parse failed, oid:{} value:{}", oid, tmp_val);
            }
          }
            break;
          case XbrotherValueType::VFloat:
            if(is_valid_time(tmp_val)){
              double hours = time_to_hours(tmp_val);
              tmp_val = std::to_string(hours);
            }
            result = std::atof(tmp_val.c_str());
            break;
          case XbrotherValueType::VString: {
            std::string local_date;
            if (ParseSnmpTimestampToLocalDate(tmp_val, local_date)) {
              result = local_date;
            }
            break;
          }
          default:
            break;
        }}else if (value_is_null) {
          result = "-";
          spot_status = XbrotherStatus::CommunicationError;
        }

        unsigned char dummy_buf[6];
        memcpy((void*)dummy_buf, "dummy", 5);
        if (value_valid && spot->spot_parser_->Parse(dummy_buf, 6, result)) {
          std::lock_guard<std::mutex> lock(spot->mtxVal_);
          spot->lastValue_ = result;
          spot->data_ms = static_cast<uint64_t>(now_ms);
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
        if(1 == result.index()){
          float rst_tmp = std::get<1>(result);
          if(std::isnan(rst_tmp)){
            return;
          }else{
            	valTxt = std::to_string(rst_tmp);
              if (true == reg_spot) {
                Debug("snmp read command trigger spot id:{0} standard_id:{1}  val:{2}", spot->id,spot->standard_id,val_str);
              }
          }
        }
        // std::cout << "---> spot id:" << spot->resource_id << "    val:" <<
        // val_str << std::endl;
        if (command.spotidToUnit_.find(spot->resource_id) != command.spotidToUnit_.end()) {
          SpotValueManager::Instance().SetResourceIdToUnit(spot->resource_id, command.spotidToUnit_[spot->resource_id]);
        }
        valList.emplace_back(
            valueQuality, spot->spot_type, valueLable, spot->data_ms / 1000,
            spot->data_ms, static_cast<uint64_t>(collect_time), spot->id, spot_status,
            spot->resource_id, spot->standard_id, valTxt, reason, val_type);
        };

      //match regex frist
      {
        auto cmd_brd = command.board_.lock();
        if (cmd_brd != nullptr) {
        std::shared_ptr<SnmpCommand> cmd_regex = nullptr;
        if (cmd_brd->read_commands_.size() > 1) {
          cmd_regex = std::dynamic_pointer_cast<SnmpCommand>(cmd_brd->read_commands_[1]);
        } else {
          Debug("snmp PushValue board:{} has no regex command, read_cmds:{} cmd:{}",
                cmd_brd->board_info_ ? cmd_brd->board_info_->resource_id : "",
                cmd_brd->read_commands_.size(), command.id_);
        }
        if (nullptr == cmd_regex) {
          if (cmd_brd->read_commands_.size() > 1) {
            Error("snmp cmd regex is nullptr board:{} read_cmds:{} cmd:{}",
                  cmd_brd->board_info_ ? cmd_brd->board_info_->resource_id : "",
                  cmd_brd->read_commands_.size(), command.id_);
          }
        } else {
          if(!cmd_regex->spotsRegex_.empty()){
            for(auto &kv:cmd_regex->spotsRegex_){
              //Debug("snmp read command regexspots key:{}",kv.first);
              std::regex oid_pattern (kv.first);
              if(std::regex_match(oid,oid_pattern )){
                  for(auto &spot:kv.second){
                    if(nullptr != spot){
                      fillingSpot(spot,true);
                    }
                  }
              }
            }
          }
        }
       }
      }
      std::shared_ptr<Spot> spot = nullptr;
      try {
        spot = snmpCmd.spotMap_.at(oid);
        fillingSpot(spot, false);
      } catch (std::out_of_range) {
        continue;
      }

      // spot->last_collect_time = collect_time;
      // auto val_type = spot->value_type;
      // std::variant<int64_t, double, std::string> result = val_str;
      // switch (val_type) {
      //   case XbrotherValueType::VInt:
      //     result = (int64_t)std::atoll(val_str);
      //     break;
      //   case XbrotherValueType::VFloat:
      //     result = std::atof(val_str);
      //     break;
      //   case XbrotherValueType::VString:
      //   default:
      //     break;
      // }

      // unsigned char dummy_buf[6];
      // memcpy((void*)dummy_buf, "dummy", 5);
      // if (spot->spot_parser_->Parse(dummy_buf, 6, result)) {
      //   std::lock_guard<std::mutex> lock(spot->mtxVal_);
      //   spot->lastValue_ = result;
      //   spot->data_ms = static_cast<uint64_t>(now_ms);
      // } else {
      //   std::lock_guard<std::mutex> lock(spot->mtxVal_);
      //   result = spot->lastValue_;
      // }
      // std::string valTxt;
      // switch (result.index()) {
      //   case 0:
      //     valTxt = std::to_string(std::get<0>(result));
      //     break;
      //   case 1:
      //     valTxt = fmt::format("{:.8G}", std::get<1>(result));
      //     break;
      //   case 2:
      //     valTxt = std::get<2>(result);
      //     break;
      // }

      // // std::cout << "---> spot id:" << spot->resource_id << "    val:" <<
      // // val_str << std::endl;
      // valList.emplace_back(
      //     valueQuality, spot->spot_type, valueLable, spot->data_ms / 1000,
      //     spot->data_ms, static_cast<uint64_t>(collect_time), spot->id, sts,
      //     spot->resource_id, spot->standard_id, valTxt, reason);
    }
  }

  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      int tnow = std::time(0);
      {
        std::lock_guard<std::mutex> lock(mtxLog_);
        spc += valList.size();
        if (tnow - tbe > 10) {
          std::cout << "------v2 val list snmp throughput 10s spot cout:" << spc
                    << std::endl;
          tbe = tnow;
          spc = 0;
          /* code */
        }
      }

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

CommandStatus SnmpPingpongCommandExecutor::WaitPrevCmd(Board& board) {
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
    if (auto agent = board.agent_.lock();
        (agent != nullptr && agent->HasControlCommand())) {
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

int SnmpPingpongCommandExecutor::WaitThisCmd(Board& board, Command& command) {
  // 命令采集间隔
  int cmdInterval = board.board_info_->limit_interval;
  //只有读命令才按命令间隔进行延时
  if (command.command_type_ == CommandType::ReadCommand) {
    while (cmdInterval > 50) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      cmdInterval -= 50;
      if (auto agent = board.agent_.lock();
          (agent != nullptr && agent->HasControlCommand())) {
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

CommandStatus SnmpPingpongCommandExecutor::Do(ICommand& cmd,
                                              ITransfer& transfer) {
  SnmpCommand& command = dynamic_cast<SnmpCommand&>(cmd);
  command.execTime_ = std::chrono::system_clock::now();

  // skip,should return ok, so can exec next cmd, sleep 100ms
  if (true == command.is_trap_) {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    return CommandStatus::kStatusSkiped;
  }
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
    if ((boardSts == XbrotherStatus::StopCollect) &&
        (command.forceExec_ == false)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      return CommandStatus::kStatusStop;
    }
  }
  command.forceExec_ = false;  //做完一次采集，就将强制执行清空
  defer _{nullptr, [&](auto&&) { WaitThisCmd(*board, command); }};

  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = 0;
  }
  if (command.retryNum_ < 0) {
    command.retryNum_ = 0;
  }
  command.retryNum_++;

  transfer.Flush();

  int len_pack = command.request_->pack();
  if(0 == len_pack) {
      if(!command.spotsRegex_.empty()){
      for(auto &kv:command.spotsRegex_){
        Info("snmp exector cmd pack len = zero regex oid key:{}",kv.first);
      }
    }
    return CommandStatus::kStatusSkiped;
  }
  command.response_->buf.clear();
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
  int rcs = transfer.Send((const char*)command.request_->buf.data(),
                          command.request_->buf.size());

  if (rcs <= 0) {
    {
      std::lock_guard<std::mutex> lock(mtxLog_);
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
    MetricManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusSendFail;
  }

  bool firstRcv = true;

  char buffer[2048];
  bool done = false;
  command.response_->buf.clear();
  begin_timestamp = std::chrono::system_clock::now();
  int parseResult;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 2048, -1);
    if(-2 == sz){
      return CommandStatus::kStatusCancel;
    }
    firstRcv = false;
    if (sz <= 0) {
      break;
    }

    int length = command.response_->buf.size();
    command.response_->buf.resize(sz + length);
    std::memcpy(&command.response_->buf[length], buffer, sz);
    parseResult = command.response_->unpack();
    if (parseResult > 0) {
      done = true;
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

  std::string pkgTxtReq =
      fmt::format("{:02X}", fmt::join(command.request_->buf, " "));
  std::string pkgTxtResp =
      fmt::format("{:02X}", fmt::join(command.response_->buf, " "));
  OpTrace("brd:{} cmdID:{} Trace Send Buff:{}", board->board_info_->resource_id,
          command.id_, pkgTxtReq);
  OpTrace("brd:{} cmdID:{} Trace Recv Buff:{}", board->board_info_->resource_id,
          command.id_, pkgTxtResp);
  command.response_->timestamp = std::chrono::system_clock::now();
  orderMetric.last_collect_time_ =
      std::chrono::duration_cast<std::chrono::seconds>(
          command.request_->timestamp.time_since_epoch())
          .count();
  if (!done) {
    {
      std::lock_guard<std::mutex> lock(mtxLog_);
      auto current_time = std::chrono::steady_clock::now();
      auto time_elapsed = current_time - last_log_time_;
      if (isFisrt_ || time_elapsed >= std::chrono::hours(1)) {
        if (isFisrt_) {
          isFisrt_ = false;
        }
        last_log_time_ = std::chrono::steady_clock::now();
        ComError("brd:{} cmdID:{}  Send: {} \n brd:{} cmdID:{}  Recv:{}",
                 board->board_info_->resource_id, command.id_, pkgTxtReq,
                 board->board_info_->resource_id, command.id_, pkgTxtResp);
      }
    }
    if (command.response_->buf.size() > 0) {
      if (parseResult == 0) {
        boardMetric.not_enough_count_++;
        orderMetric.not_enough_count_++;
      } else {
        boardMetric.bits_error_count_++;
        orderMetric.bits_error_count_++;
      }
      MetricManager::Instance().AddMetric(boardMetric, orderMetric);
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    boardMetric.no_response_count_++;
    orderMetric.no_response_count_++;
    MetricManager::Instance().AddMetric(boardMetric, orderMetric);
    return CommandStatus::kStatusNoResponse;  //没有回包
  }
  MetricManager::Instance().AddMetric(boardMetric, orderMetric);
  {
    std::lock_guard<std::mutex> lock(mtxLog_);
    isFisrt_ = true;
  }
  return CommandStatus::kStatusOK;
}

int SnmpPingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  auto brd = command.board_.lock();
  if (brd == nullptr) {
    Error("snmp Exec failed, board expired cmd:{}", command.id_);
    return CommandStatus::kStatusNoBoard;
  }
  int cmdSts;
  int retry_times = (brd->retry_times_ <= 0) ? 1 : brd->retry_times_;
  for (int i = 0; i < retry_times; ++i) {
    cmdSts = Do(cmd, transfer);
    if(CommandStatus::kStatusCancel == cmdSts){
      Info("board {}, cmd {} recv signal to exit", brd->board_info_->resource_id, command.id_);
      cmdSts = CommandStatus::kStatusNoResponse;
      break;
    }
    brd->last_command_id_ = command.id_;
    if (command.retryNum_ >= brd->retry_times_ && ((cmdSts & 0xf0) == 0x10)) {
      cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
    }
    if (brd->status_.Value() != XbrotherStatus::StopCollect) {
      if (cmdSts == CommandStatus::kStatusOK) {
        command.reason_ = XbrotherComReason::OK;
        command.retryNum_ = 0;
        PushValue(command, XbrotherStatus::Normal);  //正常数据
        break;
      } else if ((cmdSts & 0xff00) ==
                 CommandStatus::kStatusLimitOut) {  //重试超限
        if (brd->retry_times_ > 1) {
          Error(
              "brd:{} Cmd:{} ExecTimes LimitOut,command.retryNum_ :{}>=reach "
              "retryTimes:{}",
              brd->board_info_->resource_id, command.id_, command.retryNum_,
              brd->retry_times_);
        }

        if ((cmdSts & 0xf0) == CommandStatus::kStatusResponseErr) {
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
      // 执行返回处休眠采集间隔
      WaitThisCmd(*brd, command);
    }
  }
  command.Notify(cmdSts);
  command.DO(
      cmdSts);  //这个是关键步骤，用于Command自定义执行流程。参考assets驱动实现
  // Info("snmp board:{} exec cmd sts:{}", brd->board_info_->resource_id,cmdSts);

  if ((cmdSts & 0xff) == 0) {
    command.xSts_ = XbrotherStatus::Normal;
  } else if ((cmdSts & 0xff) == CommandStatus::kStatusStop) {
    command.xSts_ = XbrotherStatus::StopCollect;
  } else if ((cmdSts & 0x0100) == CommandStatus::kStatusLimitOut) {
    command.xSts_ = XbrotherStatus::CommunicationError;
  }
  if (command.xSts_ != command.xStsPrev_) {
    command.xStsPrev_ = command.xSts_;
    if ((command.xSts_ == XbrotherStatus::StopCollect) ||
        (command.xSts_ == XbrotherStatus::CommunicationError)) {
      if (command.xSts_ == XbrotherStatus::CommunicationError) {
        command.reason_ = XbrotherComReason::NoResponse;
      }
      PushValue(command, command.xSts_);
      {
        std::lock_guard<std::mutex> lock(mtxPeriod_);
        periodCommandHandler_->AddPeriodCommand(command);
      }
    }
  } else {
    // 一次性数据需要一个周期处理过程，防止单次失败丢失数据
    if ((command.xSts_ == XbrotherStatus::StopCollect) ||
        (command.xSts_ == XbrotherStatus::CommunicationError)) {
      if (command.xSts_ == XbrotherStatus::CommunicationError) {
        command.reason_ = XbrotherComReason::NoResponse;
      }
      {
        std::lock_guard<std::mutex> lock(mtxPeriod_);
        periodCommandHandler_->ProcPeriodCommand(command, command.xSts_);
      }
    }
  }

  if (auto brd = command.board_.lock(); brd != nullptr) {
    if (command.inDebug && CommandRealDO(cmdSts)) {
      std::shared_ptr<CommandLog> cmdLog =
          std::make_shared<CommandLog>(command);
      brd->AddDebugLog(cmdLog);
    }
    brd->capture_.Capture(command);
    brd->status_.SetCommandState(brd->board_info_->resource_id, command);
  }
  //执行返回处休眠采集间隔
  WaitThisCmd(*brd, command);
  return cmdSts;
}
