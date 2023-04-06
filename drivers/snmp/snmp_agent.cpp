
#include "snmp_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <string_view>

#include "iostream"
#include "log/log.h"
#include "protocol/snmp_command.h"
#include "snmp_command_executor.h"
#include "snmp_pp/auth_priv.h"
#include "snmp_pp/collect.h"
#include "snmp_pp/notifyqueue.h"
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/snmpmsg.h"
#include "snmp_pp/uxsnmp.h"
#include "spot_value_manager.h"
#include "util/util.h"
#ifdef SNMP_PP_NAMESPACE
using namespace Snmp_pp;
#endif

// transfer=UdpServerTransfer;port=162;timeout=4000
SnmpAgent::SnmpAgent(const BoardInfo& info) : AbstractAgent(info) {
  executor_ = std::make_shared<SnmpPingpongCommandExecutor>();

  trapThread_ = std::thread(&SnmpAgent::StartTrap, this, (info.transfer_param));
}

SnmpAgent::~SnmpAgent() {
  if (trapThread_.joinable()) {
    trapThread_.join();
  }
}

int SnmpAgent::Match(std::string params) {
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));

  auto transfer = paramKV["transfer"];

  if (transfer == "ComTransfer") {
    if (paramKV["com"] != params_["com"]) {
      return -1;
    }
  } else if ((transfer == "TcpTransfer") || (transfer == "UdpTransfer")) {
    if (paramKV["ip"] != params_["ip"] || (paramKV["port"] != params_["port"])) {
      return -1;
    }
  } else if ((transfer == "UdpServerTransfer")) {
    if (paramKV["port"] != params_["port"]) {
      return -1;
    }
  }

  return 0;
}

int SnmpAgent::AddBoard(std::shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    paramLine_ = board->board_info_->transfer_param;

    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::string b_ip = std::string(params["ip"]);
  board_map_[b_ip] = board;
  std::cout << "agent add bord ip:" << b_ip << std::endl;

  //保存board的pre信息，以便确定是否推送
  std::shared_ptr<BoarddPreInfo> pre_info = std::make_shared<BoarddPreInfo>();
  //保证启动后，对trap测点的及时更新。
  pre_info->status_ = XbrotherStatus::UnKown;
  pre_info->protocol_ = "dummy_protocol";
  pre_info->update_t_ = 0;
  board_pre_info_[board->board_info_->resource_id] = pre_info;

  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  if (threadNum > threadNum_ && threadNum <= 1000) threadNum_ = threadNum;

  Reset();
  return 0;
}

int SnmpAgent::DelBoard(std::string resource_id) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
      brd->second->Deleted = true;
      brd->second->agent_.reset();
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
  }

  for (auto& brd_item : board_map_) {
    auto brd = brd_item.second;
    std::string brd_res_id = brd->board_info_->resource_id;
    if (brd_res_id == resource_id) {
      auto brd_ip = brd_item.first;
      board_map_.erase(brd_ip);
      break;
    }
  }

  board_pre_info_.erase(resource_id);

  Reset();
  return 0;
}

void SnmpAgent::StartTrap(std::string params) {
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));
  auto trap_tf = paramKV["transfer"];
  if ("UdpServerTransfer" != trap_tf) {
    return;
  }

  auto transfer = xbrother::transfer::CreateTransfer(params.c_str());
  if (nullptr == transfer) {
    // log error
    return;
  }
  int time_now = 0;
  char buffer[2048];
  int recv_len = 0;
  std::shared_ptr<BoarddPreInfo> pre_info_ptr = nullptr;
  while (true) {
    memset(buffer, 0, 2048);
    memcpy(buffer, "server", 6);
    int sz = transfer->Recv(buffer, 2048, -1);
    if (sz <= 0) {
      for (auto& brd_item : board_map_) {
        auto brd = brd_item.second;
        // find pre info of brd
        std::string brd_res_id = brd->board_info_->resource_id;
        if (board_pre_info_.count(brd_res_id)) {
          pre_info_ptr = board_pre_info_[brd_res_id];
        } else {
          continue;
        }

        auto curSts = brd->status_.Value();
        auto curParam = brd->board_info_->protocol_param;
        time_now = std::time(0);

        if (curSts != pre_info_ptr->status_ || time_now - pre_info_ptr->update_t_ > 120 || curParam != pre_info_ptr->protocol_) {
          if (curSts != pre_info_ptr->status_) pre_info_ptr->status_ = curSts;
          if (time_now != pre_info_ptr->update_t_) pre_info_ptr->update_t_ = time_now;
          if (curParam != pre_info_ptr->protocol_) pre_info_ptr->protocol_ = curParam;

          std::vector<SpotValue> valList;
          auto brdSts = (brd->status_.Value()) == XbrotherStatus::StopCollect ? XbrotherStatus::StopCollect : XbrotherStatus::Normal;
          std::shared_ptr<SnmpCommand> cmd_trap = std::dynamic_pointer_cast<SnmpCommand>(brd->read_commands_[0]);
          for (auto& spot_item : cmd_trap->spotMap_) {
            auto spot = spot_item.second;
            //设置默认值
            std::string val_str = "0";
            try {
              switch (spot->value_type) {
                case XbrotherValueType::VInt:
                  val_str = std::to_string(std::get<0>(spot->lastValue_));
                  break;
                case XbrotherValueType::VFloat:
                  val_str = std::to_string(std::get<1>(spot->lastValue_));
                  break;
                case XbrotherValueType::VString:
                  val_str = std::get<std::string>(spot->lastValue_);
                default:
                  break;
              }
            } catch (std::bad_variant_access&) {
              // todo error
            }
            valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, val_str, brdSts, std::time(nullptr));
          }
          if (valList.size() > 0) {
            SpotValue brdVal;
            brdVal.resource_id = brd->board_info_->resource_id;
            brdVal.status = brd->status_.Value();
            brdVal.value = std::to_string((int)brdVal.status);
            brdVal.timestamp = std::time(nullptr);
            SpotValueManager::Instance().AddValue(brdVal, valList);
          }
        }
      }
      continue;
    }

    unsigned char u_buffer[6];
    memcpy((void*)u_buffer, buffer, 6);
    struct sockaddr_in remote_addr;
    remote_addr.sin_addr.s_addr = (in_addr_t)((u_buffer[0] << 24) | (u_buffer[1] << 16) | (u_buffer[2] << 8) | (u_buffer[3]));
    std::string ip_str = inet_ntoa(remote_addr.sin_addr);
    // remote_addr.sin_port = htons((uint16_t)(u_buffer[4] << 8) | (u_buffer[5]));
    // std::string port_str = std::to_string(remote_addr.sin_port);
    std::cout << "trap recv bord ip:" << ip_str << std::endl;

    if (0 == board_map_.count(ip_str)) {
      // log_error
      continue;
    }

    auto board = board_map_.at(ip_str);
    std::shared_ptr<SnmpCommand> cmd_trap = std::dynamic_pointer_cast<SnmpCommand>(board->read_commands_[0]);
    if (nullptr == cmd_trap) {
      // log_error;
      continue;
    }
    SnmpMessage snmpmsg;
    int st_msg = snmpmsg.load((uint8_t*)buffer + 6, sz - 6);
    if (st_msg != SNMP_CLASS_SUCCESS) {
      continue;
    }

    Pdu pdu;  // construct a Pdu object
    snmp_version version;
    OctetStr community;

    int st_pdu = snmpmsg.unload(pdu, community, version);
    if (st_pdu != SNMP_CLASS_SUCCESS) {
      // log_error
      continue;
    }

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

      std::cout << "trap oid:" << oid << "  val:" << val_str << std::endl;
      if (cmd_trap->spotMap_.count(oid) == 0) {
        continue;
      }
      auto spot = cmd_trap->spotMap_.at(oid);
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
      auto ret = spot->spot_parser_->Parse(dummy_buf, 6, result);
      spot->lastValue_ = result;
      valList.emplace_back(spot->standard_id, spot->id, spot->resource_id, val_str, XbrotherStatus::Normal, std::time(nullptr));
    }
    if (valList.size() > 0) {
      auto brd = cmd_trap->board_.lock();
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      SpotValueManager::Instance().AddValue(brdVal, valList);
    }
  }
}

// port no use
// std::string port_str = std::to_string(remote_addr.sin_port);
// remote_addr.sin_port = htons((uint16_t)(u_buffer[4] << 8) | (u_buffer[5]));
// StartTrap(params) {
//   auto transfer = xbrother::transfer::CreateTransfer(tranferParam.c_str());
//   trapTransfer = <TrapServerTransfer()>(transfer);
//   trapTransfer->StartListen();
//   while (true) {
//     len = transfer->recv(devAddr);
//     boardMgr->GetBoard();
//     findBoard;
//     findSpot;
//   }
// }

// commands.request_ = ip + port + pdu;