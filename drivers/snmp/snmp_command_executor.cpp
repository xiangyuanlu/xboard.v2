#include "snmp_command_executor.h"

#include <absl/strings/strip.h>
#include <board.h>
#include <fmt/core.h>
#include <libsnmp.h>

#include <functional>
#include <string_view>

#include "command_log.h"
#include "protocol/snmp_command.h"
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

int SnmpPingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
  static int spc = 0;
  static int tbe = std::time(0);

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

  //如果解析失败，包括未收到包，收包解析错误。
  if (st_msg != SNMP_CLASS_SUCCESS || st_pdu != SNMP_CLASS_SUCCESS || 0 >= pdu_count) {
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
      valList.emplace_back(spot->id, spot->resource_id, valTxt, sts, std::time(nullptr));
    }
  } else {
    for (int i = 0; i < pdu.get_vb_count(); i++) {
      pdu.get_vb(vb, i);
      auto val_str = vb.get_printable_value();
      Oid oid_rsp;
      vb.get_oid(oid_rsp);
      auto oid = oid_rsp.get_printable();

      //如果是写命令，snmp应该将写指令的内容返回，以此判断写指令是否执行成功
      if (command.command_type_ == CommandType::WriteCommand) {
        // std::cout << "write response oid:" >> oid_tripsuf << "  cur_val:" << val_str << std::endl;
        return 0;
      }
      std::shared_ptr<Spot> spot = nullptr;
      try {
        spot = snmpCmd.spotMap_.at(oid);
      } catch (std::out_of_range) {
        continue;
      }

      auto val_type = spot->value_type;
      std::variant<int64_t, double, std::string> result = val_str;
      switch (val_type) {
        case XbrotherValueType::VInt:
          result = (int64_t)std::atoll(val_str);
          break;
        case XbrotherValueType::VFloat:
          result = std::atof(val_str);
          break;
        case XbrotherValueType::VString:
        default:
          break;
      }

      unsigned char dummy_buf[6];
      memcpy((void*)dummy_buf, "dummy", 5);
      if (spot->spot_parser_->Parse(dummy_buf, 6, result)) {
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

      // std::cout << "---> spot id:" << spot->resource_id << "    val:" << val_str << std::endl;
      valList.emplace_back(spot->id, spot->resource_id, valTxt, sts, std::time(nullptr));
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
      SpotValueManager::Instance().AddValue(brdVal, valList);
    }
  }
  return 0;
}

// int SnmpPingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts) {
//   static int spc = 0;
//   static int tbe = std::time(0);

//   std::vector<SpotValue> valList;
//   //采集失败，推上个值
//   if (XbrotherStatus::Normal != sts) {
//     auto& spotList = command.spots_;
//     if (spotList.size() < 1) return 0;
//     std::variant<int64_t, double, std::string> result;
//     for (auto& spot : spotList) {
//       std::lock_guard<std::mutex> lock(spot->mtxVal_);
//       result = "-";

//       std::string valTxt;
//       switch (result.index()) {
//         case 0:
//           valTxt = std::to_string(std::get<0>(result));
//           break;
//         case 1:
//           valTxt = fmt::format("{:.8G}", std::get<1>(result));
//           break;
//         case 2:
//           valTxt = std::get<2>(result);
//           break;
//       }
//       valList.emplace_back(spot->id, spot->resource_id, valTxt, sts, std::time(nullptr));
//     }
//   } else {
//     unsigned char* buffer = command.response_->buf.data();
//     int size = command.response_->buf.size();
//     if (0 >= size) return 0;
//     SnmpMessage snmpmsg;
//     int st_msg = snmpmsg.load(buffer, size);
//     if (st_msg != SNMP_CLASS_SUCCESS) {
//       return st_msg;
//     }
//     Pdu pdu;  // construct a Pdu object
//     snmp_version version;
//     OctetStr community;
//     int st_pdu = snmpmsg.unload(pdu, community, version);
//     if (st_pdu != SNMP_CLASS_SUCCESS) {
//       return st_pdu;
//     }

//     SnmpCommand& snmpCmd = dynamic_cast<SnmpCommand&>(command);
//     Vb vb;

//     for (int i = 0; i < pdu.get_vb_count(); i++) {
//       pdu.get_vb(vb, i);
//       auto val_str = vb.get_printable_value();
//       Oid oid_rsp;
//       vb.get_oid(oid_rsp);
//       auto oid = oid_rsp.get_printable();

//       //如果是写命令，snmp应该将写指令的内容返回，以此判断写指令是否执行成功
//       if (command.command_type_ == CommandType::WriteCommand) {
//         // std::cout << "write response oid:" >> oid_tripsuf << "  cur_val:" << val_str << std::endl;
//         return 0;
//       }
//       std::shared_ptr<Spot> spot = nullptr;
//       try {
//         spot = snmpCmd.spotMap_.at(oid);
//       } catch (std::out_of_range) {
//         continue;
//       }

//       auto val_type = spot->value_type;
//       std::variant<int64_t, double, std::string> result = val_str;
//       switch (val_type) {
//         case XbrotherValueType::VInt:
//           result = (int64_t)std::atoll(val_str);
//           break;
//         case XbrotherValueType::VFloat:
//           result = std::atof(val_str);
//           break;
//         case XbrotherValueType::VString:
//         default:
//           break;
//       }

//       unsigned char dummy_buf[6];
//       memcpy((void*)dummy_buf, "dummy", 5);
//       if (spot->spot_parser_->Parse(dummy_buf, 6, result)) {
//         std::lock_guard<std::mutex> lock(spot->mtxVal_);
//         spot->lastValue_ = result;
//       } else {
//         std::lock_guard<std::mutex> lock(spot->mtxVal_);
//         result = spot->lastValue_;
//       }

//       // std::cout << "---> spot id:" << spot->resource_id << "    val:" << val_str << std::endl;
//       valList.emplace_back(spot->id, spot->resource_id, val_str, sts, std::time(nullptr));
//     }
//   }

//   if (valList.size() > 0) {
//     auto brd = command.board_.lock();
//     if (brd != nullptr) {
//       int tnow = std::time(0);
//       spc += valList.size();
//       if (tnow - tbe > 10) {
//         std::cout << "------v2 val list snmp throughput 10s spot cout:" << spc << std::endl;
//         tbe = tnow;
//         spc = 0;
//         /* code */
//       }

//       SpotValue brdVal;
//       brdVal.resource_id = brd->board_info_->resource_id;
//       brdVal.status = brd->status_.Value();
//       brdVal.value = std::to_string((int)brdVal.status);
//       brdVal.timestamp = std::time(nullptr);
//       SpotValueManager::Instance().AddValue(brdVal, valList);
//     }
//   }
//   return 0;
// }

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

int SnmpPingpongCommandExecutor::WaitThisCmd(Board& board, Command& command) {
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

CommandStatus SnmpPingpongCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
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
  if (command.retryNum_ >= board->retry_times_) {
    command.retryNum_ = Board::MaxTryNum;
  }
  transfer.Flush();

  command.request_->pack();
  command.response_->buf.clear();
  int rcs = transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());
  if (command.inTrace) {
    command.request_->timestamp = std::chrono::system_clock::now();
  }
  if (rcs <= 0) {
    return CommandStatus::kStatusSendFail;
  }

  bool firstRcv = true;

  char buffer[2048];
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 2048, -1);
    firstRcv = false;
    if (sz <= 0) {
      break;
    }

    if (command.inTrace && command.response_->buf.size() <= 0) {
      command.response_->timestamp = std::chrono::system_clock::now();
    }
    command.response_->buf.resize(sz);
    memcpy(&(command.response_->buf[0]), buffer, sz);
    int parseResult = command.response_->unpack();
    if (parseResult > 0) {
      done = true;
      break;
    }
    if (parseResult < 0) {
      break;
    }
  }
  if (!done) {
    if (command.response_->buf.size() > 0) {
      return CommandStatus::kStatusResponseErr;  //回包错误
    }
    return CommandStatus::kStatusNoResponse;  //没有回包
  }

  return CommandStatus::kStatusOK;
}

int SnmpPingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  int cmdSts = Do(cmd, transfer);
  if (command.retryNum_ >= Board::MaxTryNum && ((cmdSts & 0xf0) == 0x10)) {
    cmdSts = cmdSts | CommandStatus::kStatusLimitOut;
  }
  if (auto brd = command.board_.lock(); brd->status_.Value() != XbrotherStatus::StopCollect) {
    if (cmdSts == CommandStatus::kStatusOK) {
      command.retryNum_ = 0;
      PushValue(command, XbrotherStatus::Normal);                      //正常数据
    } else if ((cmdSts & 0xff00) == CommandStatus::kStatusLimitOut) {  //重试超限
      if (cmdSts & 0xf0 == CommandStatus::kStatusResponseErr) {
        PushValue(command, XbrotherStatus::ErrorData);  //回包错误
      } else {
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