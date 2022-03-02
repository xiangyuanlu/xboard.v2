#include "snmp_command_executor.h"

#include <absl/strings/strip.h>
#include <board.h>
#include <libsnmp.h>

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

int SnmpPingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  SnmpCommand& command = dynamic_cast<SnmpCommand&>(cmd);
  if (true == command.is_trap_) {
    return 0;
  }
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

  char buffer[2048];
  command.response_->buf.clear();
  bool done = false;
  for (;;) {
    //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    int sz = transfer.Recv(buffer, 2048, recv_len == 0 ? -1 : 20);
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

    SnmpCommand& snmpCmd = dynamic_cast<SnmpCommand&>(cmd);
    Vb vb;
    std::vector<SpotValue> valList;
    for (int i = 0; i < pdu.get_vb_count(); i++) {
      pdu.get_vb(vb, i);
      // string_view instand
      std::string oid_str = vb.get_printable_oid();
      auto oid_strippre = absl::StripPrefix(oid_str, ".");
      auto oid_tripsuf = absl::StripSuffix(oid_strippre, ".");
      std::string oid(oid_tripsuf);
      std::string val_str = vb.get_printable_value();

      //如果是写命令，snmp应该将写指令的内容返回，以此判断写指令是否执行成功
      if (command.command_type_ == CommandType::WriteCommand) {
        // std::cout << "write response oid:" >> oid_tripsuf << "  cur_val:" << val_str << std::endl;
        return 0;
      }
      // std::cout << "snmp get rsp oid:" << oid << "  val_str:" << val_str << std::endl;
      if (snmpCmd.spotMap_.count(oid) == 0) {
        // log_error
        continue;
      }
      auto spot = snmpCmd.spotMap_.at(oid);
      auto val_type = spot->value_type;
      std::variant<int64_t, double, std::string> result = val_str;
      switch (val_type) {
        case XbrotherValueType::VInt:
          result = (int64_t)std::atoll(val_str.c_str());
          break;
        case XbrotherValueType::VFloat:
          result = std::atof(val_str.c_str());
          break;
        case XbrotherValueType::VString:
        default:
          break;
      }

      unsigned char dummy_buf[6];
      memcpy((void*)dummy_buf, "dummy", 5);
      if (spot->spot_parser_->Parse(dummy_buf, 6, result)) {
        spot->lastValue_ = result;
      } else {
        result = spot->lastValue_;
      }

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
    if (valList.size() > 0) SpotValueManager::Instance().AddValue(valList);
  }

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