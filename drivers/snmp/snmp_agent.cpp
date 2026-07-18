
#include "snmp_agent.h"
#include "snmp_value_parser.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <algorithm>
#include <string_view>

#include "iostream"
#include "log/log.h"
#include "protocol/snmp_command.h"
#include "snmp_command_executor.h"
#include "snmpv3_command_executor.h"
#include "spot_value_manager.h"
#include "util/util.h"
#include <cmath>

// transfer=UdpServerTransfer;port=162;timeout=4000
SnmpAgent::SnmpAgent(const BoardInfo& info) : AbstractAgent(info) {

  std::map<std::string_view, std::string_view> params = absl::StrSplit(info.protocol_param, absl::ByAnyChar(";="));
  std::string version = std::string(params["version"]);
  Debug("create snmp protocol_param:{}  transfer_param:{}", info.protocol_param, info.transfer_param);
  if(0 == version.compare("3")){
    Debug("create snmpv3 pingpang");
    executor_ = std::make_shared<SnmpV3PingpongCommandExecutor>();
  }else{
    Debug("create snmp pingpang");
    executor_ = std::make_shared<SnmpPingpongCommandExecutor>();
  }

  std::string snmp_param = info.protocol_param + ";" + info.transfer_param;
  Info("create snmp agent this:{} protocol_param:{} transfer_param:{}",
       static_cast<void*>(this), info.protocol_param, info.transfer_param);
  trapThread_ = std::thread(&SnmpAgent::StartSnmpTrap, this, snmp_param);
  std::string dumy_param = "";
  trapUpdateThd_ = std::thread(&SnmpAgent::RegularUpdateTrapSpots, this, dumy_param);
}

SnmpAgent::~SnmpAgent() {
  stopTrapUpdate_.store(true);
  if (trapUpdateThd_.joinable()) {
    trapUpdateThd_.join();
  }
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
  std::string r_id = board->board_info_->resource_id;
  std::string b_id = b_ip + "_" + r_id;

  //保存board的pre信息，以便确定是否推送
  std::shared_ptr<BoarddPreInfo> pre_info = std::make_shared<BoarddPreInfo>();
  //保证启动后，对trap测点的及时更新。
  pre_info->status_ = XbrotherStatus::UnKown;
  pre_info->protocol_ = "dummy_protocol";
  pre_info->update_t_ = 0;
  {
    std::lock_guard<std::mutex> lock(mtx_trap_);
    board_map_[b_id] = board;
    board_pre_info_[board->board_info_->resource_id] = pre_info;
  }
  Info("snmp AddBoard id:{} read_cmds:{} protocol:{} transfer:{}",
       b_id, board->read_commands_.size(), board->board_info_->protocol_param,
       board->board_info_->transfer_param);

  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  if (threadNum <= 1000) thread_num_.push_back(threadNum);
  auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
  if (max_it != thread_num_.end()) {
    threadNum_ = *max_it;
  }
  Info("thread num is {}", threadNum_);

  Reset();
  return 0;
}

int SnmpAgent::InitAddBoard(std::shared_ptr<Board> board) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    paramLine_ = board->board_info_->transfer_param;

    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;
  }

  std::map<std::string_view, std::string_view> params = absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::string b_ip = std::string(params["ip"]);
  std::string r_id = board->board_info_->resource_id;
  std::string b_id = b_ip + "_" + r_id;

  //保存board的pre信息，以便确定是否推送
  std::shared_ptr<BoarddPreInfo> pre_info = std::make_shared<BoarddPreInfo>();
  //保证启动后，对trap测点的及时更新。
  pre_info->status_ = XbrotherStatus::UnKown;
  pre_info->protocol_ = "dummy_protocol";
  pre_info->update_t_ = 0;
  {
    std::lock_guard<std::mutex> lock(mtx_trap_);
    board_map_[b_id] = board;
    board_pre_info_[board->board_info_->resource_id] = pre_info;
  }
  Info("snmp InitAddBoard id:{} read_cmds:{} protocol:{} transfer:{}",
       b_id, board->read_commands_.size(), board->board_info_->protocol_param,
       board->board_info_->transfer_param);

  int threadNum = 1;
  std::map<std::string_view, std::string_view> KVMap =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  //选择Agent中设备参数的最大的线程数
  if (auto kv = KVMap.find("concurrency"); kv != KVMap.end()) {
    if (absl::SimpleAtoi(kv->second, &threadNum) == false) {
      threadNum = 1;
    }
  }
  if (threadNum <= 1000) thread_num_.push_back(threadNum);
  auto max_it = std::max_element(thread_num_.begin(), thread_num_.end());
  if (max_it != thread_num_.end()) {
    threadNum_ = *max_it;
  }
  Info("thread num is {}", threadNum_);

  return 0;
}

int SnmpAgent::StartCollectAfterInit() {
  if (isInit_) {
    return 0;
  }
  Reset();
  isInit_ = true;
  return 0;
}

int SnmpAgent::DelBoard(std::string resource_id) {
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);

    if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
      RemoveConcurrency(brd->second);
      brd->second->Deleted = true;
      brd->second->agent_.reset();
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
  }

  {
    std::lock_guard<std::mutex> lock(mtx_trap_);
    for (auto& brd_item : board_map_) {
      auto brd = brd_item.second;
      if (brd == nullptr || brd->board_info_ == nullptr) {
        continue;
      }
      std::string brd_res_id = brd->board_info_->resource_id;
      if (brd_res_id == resource_id) {
        auto brd_ip = brd_item.first;
        board_map_.erase(brd_ip);
        break;
      }
    }
    board_pre_info_.erase(resource_id);
  }
  Info("snmp DelBoard resource_id:{}", resource_id);

  Reset();
  return 0;
}

SnmpAgent *bakagt = nullptr;
void SnmpAgent::callback(int reason, Snmp *snmp, Pdu &pdu, SnmpTarget &target, void *cd)
{
  if(nullptr == bakagt){
    Error("snmp trap in callback agent is null");
    return;
  }

  Vb nextVb;
  int pdu_error;
  GenAddress addr;

  target.get_address(addr);
  UdpAddress from(addr);
  Debug("snmp trap callback reason:{}  msg:{}  from:{}", reason, snmp->error_msg(reason), from.get_printable());

  pdu_error = pdu.get_error_status();
  if (pdu_error){
    Error("snmp trap rsp contains error:{}", snmp->error_msg(pdu_error));
    return;
  }
  Oid id;
  pdu.get_notify_id(id);

  //ready match board in map
  std::lock_guard<std::mutex> lock(bakagt->get_trap_mutex());
  auto board_all = bakagt->get_board_map();
  auto board_pre = bakagt->get_board_pre_info();
  std::shared_ptr<BoarddPreInfo> pre_info_ptr = nullptr;
  std::vector<SpotValue> valList;

  //time out send last value
  if(pdu.get_vb_count() > 0){
    //get src ip of trap
    std::string  src_add = from.get_printable();
    auto pos = src_add.find("/");
    std::string ip_str = src_add.substr(0,pos);
    Debug("snmp trap recv from add:{}  ip:{}  board_allsize:{}  vbcnt:{}", src_add, ip_str, board_all.size(), pdu.get_vb_count());
    for(auto &item:board_all)
    {
      std::string b_id = item.first;

      if(std::string::npos == b_id.find(ip_str)){
          Debug("snmp trap recv miss match board ip:{}  b_id:{}", ip_str, b_id);
          continue;
      }
    // if (0 == board_all.count(ip_str)) {
    //   return;
    // }

    // auto board = board_all.at(ip_str);
    auto board = item.second;
    if(nullptr == board){
        Debug("snmp trap recv match board null ip:{}  b_id:{}", ip_str, b_id);
        continue;
    }
    if (board->read_commands_.empty()) {
      Error("snmp trap board:{} read_commands empty, ip:{} b_id:{}",
            board->board_info_ ? board->board_info_->resource_id : "", ip_str, b_id);
      continue;
    }

    std::shared_ptr<SnmpCommand> cmd_trap = std::dynamic_pointer_cast<SnmpCommand>(board->read_commands_[0]);
    if (nullptr == cmd_trap) {
      Error("snmp cmd trap is nullptr board:{} read_cmds:{}",
            board->board_info_ ? board->board_info_->resource_id : "", board->read_commands_.size());
      continue;
    }

    auto fillingSpot = [&](std::shared_ptr<Spot> spot, std::string val_str, int pos) {
      auto val_type = spot->value_type;
      auto spot_status = XbrotherStatus::Normal;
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
            Error("snmp trap integer parse failed, value:{}", val_str);
          }
        }
          break;
        case XbrotherValueType::VFloat:
          result = std::atof(val_str.c_str());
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
      auto ret = value_valid && spot->spot_parser_->Parse(dummy_buf, 6, result);
      if (ret) {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        spot->lastValue_ = result;
      } else {
        std::lock_guard<std::mutex> lock(spot->mtxVal_);
        result = spot->lastValue_;
      }
      Debug("02 snmp trap spots parse id:{} standard_id:{}  val_type:{}  rst_idx:{}", 
            spot->id,spot->standard_id,val_type, result.index());
      if (result.index() == 0) {
        val_str = std::to_string(std::get<0>(result));
      } else if (result.index() == 1) {
        float rst_tmp = std::get<1>(result);
        if (std::isnan(rst_tmp)) {
          return;
        }
        val_str = std::to_string(rst_tmp);
      } else {
        val_str = std::get<2>(result);
      }
      Debug("snmp trap trigger spots id:{0} standard_id:{1}  val:{2}  pos:{3}",
            spot->id, spot->standard_id, val_str, pos);
      valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                           val_str, spot_status, std::time(nullptr));
    };

    for (int i=0; i<pdu.get_vb_count(); i++)
    {
      pdu.get_vb(nextVb, i);
      std::string oid_str = nextVb.get_printable_oid();
      auto oid_strippre = absl::StripPrefix(oid_str, ".");
      auto oid_tripsuf = absl::StripSuffix(oid_strippre, ".");
      std::string oid(oid_tripsuf);
      std::string val_str = nextVb.get_printable_value();
      Debug("snmp trap recv match trap oid:{}  val:{}",oid,val_str);
      try {
        auto spot = cmd_trap->spotMap_.at(oid);
        fillingSpot(spot, val_str,1);
      }catch(std::out_of_range){
          Error("snmp trap recv oid can not match in cmd_trap:{0}", oid);
      }
    }

    std::shared_ptr<SnmpCommand> cmd_regex = nullptr;
    if (board->read_commands_.size() > 1) {
      cmd_regex = std::dynamic_pointer_cast<SnmpCommand>(board->read_commands_[1]);
    } else {
      Debug("snmp trap board:{} has no regex command read_cmds:{}",
            board->board_info_ ? board->board_info_->resource_id : "", board->read_commands_.size());
    }
    if (nullptr != cmd_regex) {
    for (int i=0; i<pdu.get_vb_count(); i++)
    {
      pdu.get_vb(nextVb, i);
      std::string oid_str = nextVb.get_printable_oid();
      auto oid_strippre = absl::StripPrefix(oid_str, ".");
      auto oid_tripsuf = absl::StripSuffix(oid_strippre, ".");
      std::string oid(oid_tripsuf);
      std::string val_str = nextVb.get_printable_value();
      Debug("snmp trap recv match regex oid:{}  val:{}",oid,val_str);
  
      //match regex
      if(!cmd_regex->spotsRegex_.empty()){
        for(auto &kv:cmd_regex->spotsRegex_){
          Debug("snmp regexspots key:{}",kv.first);
          std::regex oid_pattern (kv.first);
          if(std::regex_match(oid,oid_pattern )){
            for(auto &spot:kv.second){
              if(nullptr != spot){
                fillingSpot(spot, val_str, 2);
              }
            }
          }
        }
      }
    }
    }

    if (valList.size() > 0) {
      auto brd = cmd_trap->board_.lock();
      SpotValue brdVal;
      brdVal.resource_id = brd->board_info_->resource_id;
      brdVal.status = brd->status_.Value();
      brdVal.value = std::to_string((int)brdVal.status);
      brdVal.timestamp = std::time(nullptr);
      if (brdVal.status == XbrotherStatus::CommunicationError) {
        brdVal.reserve1 = XbrotherComReason::NoResponse;
      }
      if (brdVal.status == XbrotherStatus::ErrorData) {
        brdVal.reserve1 = XbrotherComReason::CheckError;
      }
      if (brd->status_.Value() == XbrotherStatus::UnKown) {
        brdVal.status = XbrotherStatus::Normal;
      }
      SpotValueManager::Instance().AddValue(brdVal, valList,
                                            !brd->status_.IsEnableValueRule());
    }
    valList.clear();
  }
  }

  if (pdu.get_type() == sNMP_PDU_INFORM) {
      Debug("snmp trap recv inform:{}  val:{}",nextVb.get_printable_oid(),nextVb.get_printable_value());
      nextVb.set_value("This is the response.");
      pdu.set_vb(nextVb, 0);
      snmp->response(pdu, target);
  }
}

static const std::regex oid_regex_builder  = std::regex("^[0-9.]+$");
void SnmpAgent::RegularUpdateTrapSpots(std::string param){
  //time out send last value
  Debug("snmp trap in regular update");
  while(!stopTrapUpdate_.load()){
    {  
      std::lock_guard<std::mutex> lock(mtx_trap_);
      std::shared_ptr<BoarddPreInfo> pre_info_ptr = nullptr;
      std::vector<SpotValue> valList;
      // Debug("snmp trap board size:{}", board_map_.size());
      for (auto& brd_item : board_map_) {
        auto brd = brd_item.second;
        if(nullptr == brd) {
          Error("snmp trap RegularUpdateTrapSpots board:{} is null", brd_item.first);
          continue;
        }
        // find pre info of brd
        std::string brd_res_id = brd->board_info_->resource_id;
        // Debug("snmp trap brd_res_id:{}", brd_res_id);
        if (board_pre_info_.count(brd_res_id)) {
          pre_info_ptr = board_pre_info_[brd_res_id];
        } else {
          Debug("snmp trap brd_res_id is not count in pre_info:{}", brd_res_id);
          continue;
        }
        auto curSts = brd->status_.Value();
        auto curParam = brd->board_info_->protocol_param;
        int time_now = std::time(0);

        if (curSts != pre_info_ptr->status_ || time_now - pre_info_ptr->update_t_ > 120 || curParam != pre_info_ptr->protocol_) {
          if (curSts != pre_info_ptr->status_) pre_info_ptr->status_ = curSts;
          if (time_now != pre_info_ptr->update_t_) pre_info_ptr->update_t_ = time_now;
          if (curParam != pre_info_ptr->protocol_) pre_info_ptr->protocol_ = curParam;

          auto brdSts = (brd->status_.Value()) == XbrotherStatus::StopCollect ? XbrotherStatus::StopCollect : XbrotherStatus::Normal;
          if (brd->read_commands_.empty()) {
            Error("snmp trap RegularUpdateTrapSpots board:{} read_commands empty",
                  brd->board_info_ ? brd->board_info_->resource_id : "");
            continue;
          }
          std::shared_ptr<SnmpCommand> cmd_trap = std::dynamic_pointer_cast<SnmpCommand>(brd->read_commands_[0]);
          if (nullptr == cmd_trap) {
            Error("snmp trap RegularUpdateTrapSpots board:{} cmd_trap null read_cmds:{}",
                  brd->board_info_ ? brd->board_info_->resource_id : "", brd->read_commands_.size());
            continue;
          }

          for (auto& spot_item : cmd_trap->spotMap_) {
            auto spot = spot_item.second;
            if (nullptr == spot) {
              Error("snmp trap RegularUpdateTrapSpots board:{} cmd_trap has null spot",
                    brd->board_info_ ? brd->board_info_->resource_id : "");
              continue;
            }
            //设置默认值
            std::string val_str = "0";
            std::variant<int64_t, double, std::string> last_value;
            try {
              // switch (spot->value_type) {
              //   case XbrotherValueType::VInt:
              //     val_str = std::to_string(std::get<0>(spot->lastValue_));
              //     break;
              //   case XbrotherValueType::VFloat:
              //     val_str = std::to_string(std::get<1>(spot->lastValue_));
              //     break;
              //   case XbrotherValueType::VString:
              //     val_str = std::get<std::string>(spot->lastValue_);
              //   default:
              //     break;
              // }
              {
                std::lock_guard<std::mutex> lock(spot->mtxVal_);
                last_value = spot->lastValue_;
              }
              switch (last_value.index()) {
                case 0:
                  val_str = std::to_string(std::get<0>(last_value));
                  break;
                case 1:
                  val_str = std::to_string(std::get<1>(last_value));
                  break;
                case 2:
                  val_str = std::get<std::string>(last_value);
                default:
                  break;
              }
            } catch (std::bad_variant_access&) {
                // todo error
            }
            if(val_str.find("nan") != std::string::npos){
              val_str = "0";
            }
            Debug("03 snmp trap spots send id:{} standard_id:{}  val_type:{}  val_idx:{} val_str:{}", 
            spot->id,spot->standard_id,spot->value_type, last_value.index(), val_str);
            uint8_t reason = 0;
            if (brd->status_.Value() == XbrotherStatus::CommunicationError) {
              reason = XbrotherComReason::NoResponse;
            }
            if (brd->status_.Value() == XbrotherStatus::ErrorData) {
              reason = XbrotherComReason::CheckError;
            }
            valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                                 val_str, brdSts, std::time(nullptr), reason);
          }

          std::shared_ptr<SnmpCommand> cmd_regex = nullptr;
          if (brd->read_commands_.size() > 1) {
            cmd_regex = std::dynamic_pointer_cast<SnmpCommand>(brd->read_commands_[1]);
          } else {
            Debug("snmp trap RegularUpdateTrapSpots board:{} no regex command read_cmds:{}",
                  brd->board_info_ ? brd->board_info_->resource_id : "", brd->read_commands_.size());
          }
          if(nullptr != cmd_regex){
          for (auto& spot_item : cmd_regex->spotsRegex_) {
            std::string oid_store = spot_item.first;
            if(true == std::regex_match(oid_store,oid_regex_builder )){
              Debug("snmp trap oid_store is not regex oid:{}", oid_store);
              break;
            }
            auto spotvec = spot_item.second;
            if(0 == spotvec.size()){
              Debug("snmp trap spotvec size zero oid:{}", oid_store);
              continue;
            }
            for(auto &spot : spotvec){
              if(nullptr == spot){
                Debug("snmp trap spot null oid:{}", oid_store);
                continue;
              }
            //设置默认值
            std::string val_str = "0";
            std::variant<int64_t, double, std::string> last_value;
            try {
              // switch (spot->value_type) {
              //   case XbrotherValueType::VInt:
              //     val_str = std::to_string(std::get<0>(spot->lastValue_));
              //     break;
              //   case XbrotherValueType::VFloat:
              //     val_str = std::to_string(std::get<1>(spot->lastValue_));
              //     break;
              //   case XbrotherValueType::VString:
              //     val_str = std::get<std::string>(spot->lastValue_);
              //   default:
              //     break;
              // }
              {
                std::lock_guard<std::mutex> lock(spot->mtxVal_);
                last_value = spot->lastValue_;
              }
              switch (last_value.index()) {
                case 0:
                  val_str = std::to_string(std::get<0>(last_value));
                  break;
                case 1:
                  val_str = std::to_string(std::get<1>(last_value));
                  break;
                case 2:
                  val_str = std::get<std::string>(last_value);
                default:
                  break;
              }
            } catch (std::bad_variant_access&) {
                // todo error
            }
            if(val_str.find("nan") != std::string::npos){
              val_str = "0";
            }
            Debug("04 snmp trap spots send id:{} standard_id:{}  val_type:{}  val_idx:{} val_str:{}", 
            spot->id,spot->standard_id,spot->value_type, last_value.index(), val_str);
            uint8_t reason = 0;
            if (brd->status_.Value() == XbrotherStatus::CommunicationError) {
              reason = XbrotherComReason::NoResponse;
            }
            if (brd->status_.Value() == XbrotherStatus::ErrorData) {
              reason = XbrotherComReason::CheckError;
            }
            valList.emplace_back(spot->standard_id, spot->id, spot->resource_id,
                                 val_str, brdSts, std::time(nullptr), reason);
            }
          }
        }
          if (valList.size() > 0) {
            Debug("snmp trap in regular update spots:{}", valList.size());
            SpotValue brdVal;
            brdVal.resource_id = brd->board_info_->resource_id;
            brdVal.status = brd->status_.Value();
            brdVal.value = std::to_string((int)brdVal.status);
            brdVal.timestamp = std::time(nullptr);
            if (brd->status_.Value() == XbrotherStatus::CommunicationError) {
              brdVal.reserve1 = XbrotherComReason::NoResponse;
            }
            if (brd->status_.Value() == XbrotherStatus::ErrorData) {
              brdVal.reserve1 = XbrotherComReason::CheckError;
            }
            if (brd->status_.Value() == XbrotherStatus::UnKown) {
              brdVal.status = XbrotherStatus::Normal;
            }
            SpotValueManager::Instance().AddValue(
                brdVal, valList, !brd->status_.IsEnableValueRule());
          }
          valList.clear();
        }
      }
    } 
    std::this_thread::sleep_for(std::chrono::milliseconds(10000));
  }
}

void SnmpAgent::StartSnmpTrap(std::string params) {
  size_t pos = 0;
  while ((pos = params.find(";;",pos)) != std::string::npos) {
      params.replace(pos, 2, ";");
      pos +=1;
  }
  Debug("snmp trap params before :{}", params);
  std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));
  Debug("snmp trap params:{}", params);

  auto trap_tf = paramKV["transfer"];
  if ("UdpServerTransfer" != trap_tf) {
    return;
  }

  if (paramKV["port"].empty() || paramKV["timeout"].empty()) {
    Error("snmp trap start failed, no port or timeout params are wrong :{}", params);
    return ;
  }

  int status; 
  Snmp snmp(status);                // check construction status
  if (status != SNMP_CLASS_SUCCESS){
    Error("snmp trap session error");
    return;
  }

  std::string version = std::string(paramKV["version"]);
  Debug("snmp trap session status:{}  version:{}", status, version);
  //snmp v3
  if(0 == version.compare("3")){
    const unsigned char engineId[] = { 0x80, 0x00, 0x13, 0x70, 0xC0, 0xA8, 0x01, 0x0D };
    OctetStr engineID(engineId, 8);
    const char *filename = "snmpv3_boot_counter_trap";
    unsigned int snmpEngineBoots = 0;
    v3MP *v3_MP;

    status = getBootCounter(filename, engineID, snmpEngineBoots);
    if ((status != SNMPv3_OK) && (status < SNMPv3_FILEOPEN_ERROR)){
      Error("Error loading snmpEngineBoots counter:{}", status);
      return;
    }
    snmpEngineBoots++;
    status = saveBootCounter(filename, engineID, snmpEngineBoots);
    if (status != SNMPv3_OK){
      Error("Error saving snmpEngineBoots counter:{}", status);
      return;
    }
    int construct_status;
    v3_MP = new v3MP(engineID, snmpEngineBoots, construct_status);
    if (construct_status != SNMPv3_MP_OK){
      Error("Error initializing v3MP:{}", construct_status);
     return;
    }
    snmp.set_mpv3(v3_MP); // must be set since 3.4.0

    std::string comm_ = std::string(paramKV["community"]);
    Debug("snmp trap community param :{}", comm_);
    int pos = comm_.find("|");
    std::string ps = comm_.substr(pos+1);
    std::map<std::string_view, std::string_view> pm = absl::StrSplit(ps, absl::ByAnyChar("|:"));
    for(auto &it:pm){
      Debug("snmp trap v3 param key:{}  value:{}", it.first, it.second);
    }
    snmp_version version = version3;
    if(0 == pm.count("privPassword")){
      Error("snmp wrap param error: no privPassword");
      return ;
    }
    if(0 == pm.count("authPassword")){
      Error("snmp wrap param error: no authPassword");
      return ;
    }
    if(0 == pm.count("secName")){
      Error("snmp wrap param error: no secName");
      return ;
    }
    if(0 == pm.count("secModel")){
      Error("snmp wrap param error no secModel");
      return ;
    }
    if(0 == pm.count("secLevel")){
      Error("snmp wrap param error no secLevel");
      return ;
    }
    if(0 == pm.count("authPROTO")){
      Error("snmp wrap param error no authPROTO");
      return ;
    }
    if(0 == pm.count("privPROTO")){
      Error("snmp wrap param error no privPROTO");
      return ;
    }

    OctetStr cName="";
    OctetStr cEngineID;
    long authPROTO;
    long privPROTO;

    OctetStr privPassword = std::string(pm["privPassword"]).c_str();
    OctetStr authPassword = std::string(pm["authPassword"]).c_str();
    OctetStr secName = std::string(pm["secName"]).c_str();
    int secModel = std::stoi(std::string(pm["secModel"]));
    int secLevel = std::stoi(std::string(pm["secLevel"]));
    if(pm.count("cName") > 0){
      cName = std::string(pm["cName"]).c_str();
    }

    std::string authStr = std::string(pm["authPROTO"]);
    const char *ptr = authStr.c_str();
    if(0 == strcmp(ptr, "MD5")){
      authPROTO = SNMP_AUTHPROTOCOL_HMACMD5;
    }else if(0 == strcmp(ptr, "SHA")){
      authPROTO = SNMP_AUTHPROTOCOL_HMACSHA;
    }else if (strcasecmp(ptr, "HMAC128SHA224") == 0)
      authPROTO = SNMP_AUTHPROTOCOL_HMAC128SHA224;
    else if (strcasecmp(ptr, "HMAC192SHA256") == 0)
      authPROTO = SNMP_AUTHPROTOCOL_HMAC192SHA256;
    else if (strcasecmp(ptr, "HMAC256SHA384") == 0)
      authPROTO = SNMP_AUTHPROTOCOL_HMAC256SHA384;
    else if (strcasecmp(ptr, "HMAC384SHA512") == 0)
      authPROTO = SNMP_AUTHPROTOCOL_HMAC384SHA512;
    else{
      authPROTO = SNMP_AUTHPROTOCOL_NONE;
      Error("snmp unknown authentication:{}", ptr);
    }

    ptr = std::string(pm["privPROTO"]).c_str();
    if (strcasecmp(ptr, "DES") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_DES;
    else if (strcasecmp(ptr, "3DESEDE") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_3DESEDE;
    else if (strcasecmp(ptr, "IDEA") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_IDEA;
    else if (strcasecmp(ptr, "AES128") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_AES128;
    else if (strcasecmp(ptr, "AES192") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_AES192;
    else if (strcasecmp(ptr, "AES256") == 0)
      privPROTO = SNMP_PRIVPROTOCOL_AES256;
    else{
      privPROTO = SNMP_PRIVPROTOCOL_NONE;
      Error("snmp unknown privacy protocol:{}", ptr);
    }

    USM *usm = v3_MP->get_usm();
    usm->add_usm_user(secName,authPROTO, privPROTO, authPassword, privPassword);

  }
  //使用snmp session and call back
  OidCollection oidc;
  TargetCollection targetc;
  int trap_port = atoi(std::string(paramKV["port"]).c_str());
  Info("snmp trap port:{}", trap_port);
  snmp.notify_set_listen_port(trap_port);
  bakagt = this;
  status = snmp.notify_register(oidc, targetc, callback, NULL);
  if (status != SNMP_CLASS_SUCCESS)
  {
    Error("snmp trap notify register failed status:{}  err_msg:{}", status, snmp.error_msg(status));
    return;
  }
  Info("snmp trap start success");
  // param is timeout
  snmp.start_poll_thread(1000);
  //阻止线程函数退出
  while (!stopTrapUpdate_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5000));
  }
  snmp.stop_poll_thread();
  // no use just now   
  //  snmp.stop_poll_thread();
  //  Snmp::socket_cleanup();  // Shut down socket subsystem
}
