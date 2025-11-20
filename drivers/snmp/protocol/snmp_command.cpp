#include "snmp_command.h"

#include <absl/strings/numbers.h>

#include <iostream>

SnmpCommand::SnmpCommand(CommandType mode, std::string version, std::string community, int maxOid, std::string ip, std::string port, bool trap) {
  command_type_ = mode;
  maxOid_ = maxOid;
  request_ = std::make_shared<SnmpRequestPacket>(mode, version, community, ip, port);
  response_ = std::make_shared<SnmpResponsePacket>();
  is_trap_ = trap;
}

SnmpCommand::SnmpCommand(CommandType mode, std::string version, std::string community, int maxOid, std::string ip, std::string port, SnmpValueType v_t) {
  command_type_ = mode;
  maxOid_ = maxOid;
  request_ = std::make_shared<SnmpRequestPacket>(mode, version, community, ip, port);
  response_ = std::make_shared<SnmpResponsePacket>();

  auto req = std::dynamic_pointer_cast<SnmpRequestPacket>(request_);
  req->val_type_ = v_t;
}

bool SnmpCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string oid, bool is_regex) {
  if (false == is_regex && false == is_trap_ && spots_.size() >= maxOid_) return false;
  auto req = std::dynamic_pointer_cast<SnmpRequestPacket>(request_);
  req->oidList_.push_back(oid);
  spots_.push_back(spot);
  spotMap_[oid] = spot;
  if(true == is_regex){
    if(0 == spotsRegex_.count(oid)){
      std::vector<std::shared_ptr<Spot>> vecs;
      vecs.push_back(spot);
      spotsRegex_[oid] = vecs;
    }else{
      spotsRegex_[oid].push_back(spot);
    }
  }
  return true;
}

std::shared_ptr<ICommand> SnmpCommand::Clone(std::variant<int64_t, double, std::string>& val) {
  //请求包
  auto req = std::dynamic_pointer_cast<SnmpRequestPacket>(request_);
  auto resp = std::dynamic_pointer_cast<SnmpResponsePacket>(response_);

  std::shared_ptr<SnmpCommand> cmd = std::make_shared<SnmpCommand>(CommandType::WriteCommand, req->ver_, req->comm_, maxOid_, req->req_ip_, req->req_port_);

  cmd->board_ = this->board_;

  if (spots_.size() > 0) {
    Spot& spot = *spots_[0];
    if (val.index() == 2) {
      std::string inTxt = std::get<2>(val);
      if (auto kv = spot.stsMapper_.find(inTxt); kv != spot.stsMapper_.end()) {
        val = (int64_t)(kv->second);
      } else if (spot.value_type < XbrotherValueType::VString) {
        double inVal;
        if (absl::SimpleAtod(inTxt, &inVal) == false) {
          return nullptr;
        }
        val = inVal;
        if (spot.value_type == XbrotherValueType::VInt) {
          val = (int64_t)inVal;
        }
      }
    }

    uint8_t dummy_data[2];
    size_t dummy_len = 2;
    if (spots_[0]->spot_parser_->Parse(dummy_data, dummy_len, val)) {
      auto reqNew = std::dynamic_pointer_cast<SnmpRequestPacket>(cmd->request_);
      reqNew->args = val;
      reqNew->val_type_ = req->val_type_;
      cmd->TryPushSpot(spots_[0], req->oidList_.front());
      return cmd;
    }
  }
  return nullptr;
}
// bool ModbusCommand::T
