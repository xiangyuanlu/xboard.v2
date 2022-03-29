#include "snmp_command_executor.h"

#include <absl/strings/strip.h>
#include <board.h>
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

int SnmpPingpongCommandExecutor::PushValue(Command& command, XbrotherStatus sts, CommandLog* cmdLog) {
  static int spc = 0;
  static int tbe = std::time(0);

  unsigned char* buffer = command.response_->buf.data();
  int size = command.response_->buf.size();

  SnmpMessage snmpmsg;
  int st_msg = snmpmsg.load(buffer, size);
  if (st_msg != SNMP_CLASS_SUCCESS) {
    return st_msg;
  }
  Pdu pdu;  // construct a Pdu object
  snmp_version version;
  OctetStr community;
  int st_pdu = snmpmsg.unload(pdu, community, version);
  if (st_pdu != SNMP_CLASS_SUCCESS) {
    return st_pdu;
  }

  SnmpCommand& snmpCmd = dynamic_cast<SnmpCommand&>(command);
  Vb vb;
  std::vector<SpotValue> valList;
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
    if (cmdLog != nullptr) {
      std::vector<std::string> args;
      args.push_back(spot->name);
      args.push_back(spot->resource_id);
      args.push_back("1");
      args.push_back(val_str);
      cmdLog->LogSpot(args);
    }
    // std::cout << "---> spot id:" << spot->resource_id << "    val:" << val_str << std::endl;
    valList.emplace_back(spot->resource_id, val_str, XbrotherStatus::Normal, std::time(nullptr));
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
      brdVal.value = "";
      brdVal.status = brd->status_.Value();
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(brdVal, valList);
    }
  }
  return 0;
}

CommandStatus SnmpPingpongCommandExecutor::Do(ICommand& cmd, ITransfer& transfer) {
  SnmpCommand& command = dynamic_cast<SnmpCommand&>(cmd);
  // skip,should return ok, so can exec next cmd, sleep 100ms
  if (true == command.is_trap_) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return CommandStatus::kStatusOK;
  }
  if (command.skiped) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return CommandStatus::kStatusOK;
  }
  auto board = command.board_.lock();
  if (board == nullptr) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return CommandStatus::kStatusOK;
  }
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

    if (command.xSts_ != boardSts) {
      switch (boardSts) {
        case XbrotherStatus::CommunicationError:
          command.retryNum_ = Board::MaxTryNum;
          PushValue(command, boardSts, nullptr);
          // TODO:: 可以稍作延时
          return CommandStatus::kStatusSendFail;
        case XbrotherStatus::StopCollect:
          command.retryNum_ = Board::MaxTryNum;
          PushValue(command, boardSts, nullptr);
          return CommandStatus::kStatusStop;
        default:
          break;
      }
    }

    // board 停止采集
    if (boardSts == XbrotherStatus::StopCollect) {
      return CommandStatus::kStatusStop;
    }
  }
  std::shared_ptr<CommandLog> cmdLog;
  //使用了RAII 特性，函数返回前统一作下延时
  defer _{nullptr, [&](auto&&) {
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
                  cmdInterval = 0;
                  break;
                }
              }
              if (cmdInterval > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(cmdInterval));
              }
            }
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
  transfer.Flush();
  int rcs = transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());
  if (command.inTrace) {
    command.request_->timestamp = std::chrono::system_clock::now();
  }
  if (rcs <= 0) {
    if (cmdLog != nullptr) {
      cmdLog->errCode_ = CommandStatus::kStatusSendFail;
    }
    return CommandStatus::kStatusSendFail;
  }
  if (cmdLog != nullptr) {
    cmdLog->LogRequest((const char*)command.request_->buf.data(), command.request_->buf.size());
  }
  int recv_len = 0;

  char buffer[2048];
  command.response_->buf.clear();
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 2048, recv_len == 0 ? -1 : 20);
    if (command.inTrace && command.response_->buf.size() <= 0) {
      command.response_->timestamp = std::chrono::system_clock::now();
    }

    if (sz <= 0) {
      break;
    }
    command.response_->buf.resize(sz);
    memcpy(&(command.response_->buf[0]), buffer, sz);
    // for (int i = 0; i < sz; ++i) {
    //   command.response_->buf.push_back(buffer[i]);
    // }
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
  PushValue(command, XbrotherStatus::Normal, cmdLog.get());

  return CommandStatus::kStatusOK;
}

int SnmpPingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);
  int rc = Do(cmd, transfer);
  if (command.retryNum_ >= Board::MaxTryNum) {
    rc = rc | 0x0100;
  }

  command.Notify(rc);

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
  return rc;
}