#include "snmpv3_command_executor.h"

#include <absl/strings/strip.h>
#include <board.h>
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

using defer = std::shared_ptr<void>;

SnmpV3PingpongCommandExecutor::SnmpV3PingpongCommandExecutor() {
  periodCommandHandler_ = std::make_unique<PeriodCommandHandler>();
  periodCommandHandler_->RegisterCmdFunc([this](Command &command, XbrotherStatus sts) -> int {
    return PushValue(command, sts); 
  });
}

int SnmpV3PingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
  static int spc = 0;
  static int tbe = std::time(0);

  std::vector<SpotValue> valList;

  SnmpRequestPacket& req = dynamic_cast<SnmpRequestPacket&>(*(command.request_));
  Pdu pdu = req.getpdu();  
  SnmpCommand& snmpCmd = dynamic_cast<SnmpCommand&>(command);

  Vb vb;
  int pdu_count = pdu.get_vb_count();
  Debug("snmp response get pdu count:{}", pdu_count);
  //如果解析失败，包括未收到包，收包解析错误。
  uint8_t reason = command.reason_;
  if (0 >= pdu_count) {
    auto& spotList = command.spots_;
    if (spotList.size() < 1) return 0;
    std::variant<int64_t, double, std::string> result;
    //如果snmp协议解析失败，就属于通信错误，此时无法从buf中解析出测点的值
    if (XbrotherStatus::Normal == sts) sts = XbrotherStatus::CommunicationError;

    for (auto& spot : spotList) {
      std::lock_guard<std::mutex> lock(spot->mtxVal_);
      result = "-";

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
      valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                           valTxt, sts, std::time(nullptr), reason);
    }
  } else {
    for (int i = 0; i < pdu.get_vb_count(); i++) {
      pdu.get_vb(vb, i);
      auto val_str = vb.get_printable_value();
      Oid oid_rsp;
      vb.get_oid(oid_rsp);
      auto oid = oid_rsp.get_printable();
      Debug("snmp get oid:{}  val_str:{}",oid, val_str);

      //如果是写命令，snmp应该将写指令的内容返回，以此判断写指令是否执行成功
      if (command.command_type_ == CommandType::WriteCommand) {
        // std::cout << "write response oid:" >> oid_tripsuf << "  cur_val:" << val_str << std::endl;
        return 0;
      }
      std::shared_ptr<Spot> spot = nullptr;
      try {
        spot = snmpCmd.spotMap_.at(oid);
      } catch (std::out_of_range) {
        Error("snmp oid:{} not found in spot map", oid);
        continue;
      }

      auto val_type = spot->value_type;
      auto spot_status = sts;
      std::variant<int64_t, double, std::string> result = val_str;
      bool value_valid = true;
      switch (val_type) {
        case XbrotherValueType::VInt: {
          int64_t int_value = 0;
          if (ParseSnmpIntegerValue(val_str, int_value)) {
            result = int_value;
          } else {
            value_valid = false;
            spot_status = XbrotherStatus::CommunicationError;
            Error("snmpv3 integer parse failed, oid:{} value:{}", oid, val_str);
          }
        }
          break;
        case XbrotherValueType::VFloat:
          result = std::atof(val_str);
          break;
        case XbrotherValueType::VString: {
          std::string local_date;
          if (ParseSnmpTimestampToLocalDate(val_str, local_date)) {
            result = local_date;
          }
          break;
        }
        default:
          break;
      }

      unsigned char dummy_buf[6];
      memcpy((void*)dummy_buf, "dummy", 5);
      if (value_valid && spot->spot_parser_->Parse(dummy_buf, 6, result)) {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        spot->lastValue_ = result;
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
      Debug("snmp spot push list id:{}  resource_id:{}  val:{}", spot->id, spot->resource_id, valTxt);
      valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                           valTxt, spot_status, std::time(nullptr), reason);
    }
  }

  if (valList.size() > 0) {
    auto brd = command.board_.lock();
    if (brd != nullptr) {
      int tnow = std::time(0);
      spc += valList.size();
      if (tnow - tbe > 10) {
        std::cout << "------v2 val list snmp throughput 10s spot cout:" << spc << std::endl;
        tbe = tnow;
        spc = 0;
        /* code */
      }

      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
    }
  }
  return 0;
}

CommandStatus SnmpV3PingpongCommandExecutor::WaitPrevCmd(Board& board) {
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

int SnmpV3PingpongCommandExecutor::WaitThisCmd(Board& board, Command& command) {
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

CommandStatus SnmpV3PingpongCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  SnmpCommand& command = dynamic_cast<SnmpCommand&>(cmd);
  command.execTime_ = std::chrono::system_clock::now();

  // skip,should return ok, so can exec next cmd, sleep 100ms
  if (true == command.is_trap_) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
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
    if ((boardSts == XbrotherStatus::StopCollect) && (command.forceExec_ == false)) {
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

  if(nullptr == command.request_){
    Error("snmp request is null");
    return CommandStatus::kStatusSkiped;
  } 
  SnmpRequestPacket& req = dynamic_cast<SnmpRequestPacket&>(*(command.request_));
  int status = req.wrap();
  if(0!= status){
    Error("snmp request wrap failed");
    return CommandStatus::kStatusSendFail;
  }
  Snmp snmp(status);
  if (status != SNMP_CLASS_SUCCESS) {
    Error("snmp session create failed status:{}", status);
    return CommandStatus::kStatusSendFail;
  }
  snmp.set_mpv3 (req.getv3pm());
  auto ut = req.getUTarget();
  SnmpTarget *tg = &ut;
  status = snmp.get(req.getpdu(), *tg);
  Debug("snmp get pdu count:{}  status:{}  msg:{}", req.getpdu().get_vb_count(), status, snmp.error_msg( status));
  if (status != SNMP_CLASS_SUCCESS) {
    req.freeV3mp();
    return CommandStatus::kStatusNoResponse;
  }

  req.freeV3mp();
  return CommandStatus::kStatusOK;
}

int SnmpV3PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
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
        Error("brd:{} Cmd:{} ExecTimes LimitOut,command.retryNum_ :{}>=reach retryTimes:{}", brd->board_info_->resource_id, command.id_, command.retryNum_,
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
  return cmdSts;
}
