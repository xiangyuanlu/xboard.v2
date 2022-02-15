

#include "modbus_command.h"

#include <memory>

#include "modbus_packet.h"

ModbusCommand::ModbusCommand(ModbusMode mode, const std::string& protocol, int addr, int code, int regBegin, int regNum)
    : manual_(true) {
  request_ = std::make_shared<ModbusRequestPacket>(mode, protocol, addr, code, regBegin, regNum);
  response_ = std::make_shared<ModbusResponsePacket>(protocol, addr, code, regBegin, regNum);
}

ModbusCommand::ModbusCommand(const std::string& protocol, int maxReg, int addr, int code)
    : maxReg_(maxReg), manual_(false) {
  request_ = std::make_shared<ModbusRequestPacket>(ModbusMode::kModbusRead, protocol, addr, code, 0, 0);
  response_ = std::make_shared<ModbusResponsePacket>(protocol, addr, code, 0, 0);
}

bool ModbusCommand::TryPushSpot(std::shared_ptr<Spot> spot, uint code, uint regBegin, uint regEnd) {
  if (manual_) {
    auto req = std::dynamic_pointer_cast<ModbusRequestPacket>(request_);

    if ((req->code_ != code) || (regBegin < req->regBegin_) || (regEnd > (req->regNum_ + req->regBegin_ - 1)))
      return false;

    //计算偏移量
    auto resp = std::dynamic_pointer_cast<ModbusResponsePacket>(response_);
    int bitOffset = resp->GetRegisterBitOffset(regBegin);
    int byteOffset = bitOffset / 8;
    int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;
    spot->code_param.offset = byteOffset;
    spot->code_param.count = byteSize;
    spot->code_param.bitoffset = bitOffset - byteOffset * 8 + spot->bitOffset_;
    spot->code_param.bitcount = spot->bitSize_;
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
      int byteOffset = bitOffset / 8;
      int byteSize = (resp->GetRegisterBitNum() * (regEnd - regBegin + 1) + 7) / 8;
      spot->code_param.offset = byteOffset;
      spot->code_param.count = byteSize;
      spot->code_param.bitoffset = bitOffset - byteOffset * 8 + spot->bitOffset_;
      spot->code_param.bitcount = spot->bitSize_;

      spots_.push_back(spot);
      return true;
    }
    return false;
  }
}