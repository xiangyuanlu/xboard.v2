

#include "modbus_command.h"

#include <absl/strings/numbers.h>

#include <memory>

#include "modbus_packet.h"

ModbusCommand::ModbusCommand(CommandType mode, const std::string& protocol, int addr, int code, int regBegin,
                             int regNum)
    : manual_(true) {
  command_type_ = mode;
  request_ = std::make_shared<ModbusRequestPacket>(mode, protocol, addr, code, regBegin, regNum);
  response_ = std::make_shared<ModbusResponsePacket>(protocol, addr, code, regBegin, regNum);
}

ModbusCommand::ModbusCommand(const std::string& protocol, int maxReg, int addr, int code)
    : maxReg_(maxReg), manual_(false) {
  command_type_ = CommandType::ReadCommand;
  request_ = std::make_shared<ModbusRequestPacket>(CommandType::ReadCommand, protocol, addr, code, 0, 0);
  response_ = std::make_shared<ModbusResponsePacket>(protocol, addr, code, 0, 0);
}

//动态构建一个写命令
std::shared_ptr<ICommand> ModbusCommand::Clone(std::variant<int64_t, double, std::string>& val) {
  //请求包
  auto req = std::dynamic_pointer_cast<ModbusRequestPacket>(request_);
  auto resp = std::dynamic_pointer_cast<ModbusResponsePacket>(response_);
  std::shared_ptr<ModbusCommand> cmd = std::make_shared<ModbusCommand>(
      CommandType::WriteCommand, req->protocol_, req->addr_, req->code_, req->regBegin_, req->regNum_);
  //生成要写入的参数

  cmd->board_ = this->board_;
  int bitNum = resp->GetRegisterBitNum() * req->regNum_;
  int byteNum = (bitNum + 7) / 8;

  if (byteNum < 2) {
    byteNum = 2;
  }
  std::string args(byteNum, 0);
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
      }
    }

    if (spots_[0]->spot_parser_->Parse((uint8_t*)args.data(), byteNum, val)) {
      auto reqNew = std::dynamic_pointer_cast<ModbusRequestPacket>(cmd->request_);
      reqNew->args = std::move(args);
      return cmd;
    }
  }
  return nullptr;
}
bool ModbusCommand::TryPushSpot(std::shared_ptr<Spot> spot, uint code, uint regBegin, uint regEnd) {
  if (manual_) {
    auto req = std::dynamic_pointer_cast<ModbusRequestPacket>(request_);

    if ((req->code_ != code) || (regBegin < req->regBegin_) || (regEnd > (req->regNum_ + req->regBegin_ - 1)))
      return false;

    //计算偏移量
    auto resp = std::dynamic_pointer_cast<ModbusResponsePacket>(response_);
    int bitOffset = resp->GetRegisterBitOffset(regBegin);

    int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;

    std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

    parser->RecaculateParam(bitOffset, byteSize);

    spots_.push_back(spot);

    return true;
  } else {
    if (spots_.size() >= maxReg_) return false;
    auto req = std::dynamic_pointer_cast<ModbusRequestPacket>(request_);
    auto resp = std::dynamic_pointer_cast<ModbusResponsePacket>(response_);

    if (resp->Merge(regBegin, regEnd)) {
      req->Merge(regBegin, regEnd);
      //计算偏移量
      int bitOffset = resp->GetRegisterBitOffset(regBegin);
      int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;

      std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

      parser->RecaculateParam(bitOffset, byteSize);

      spots_.push_back(spot);
      return true;
    }
    return false;
  }
}