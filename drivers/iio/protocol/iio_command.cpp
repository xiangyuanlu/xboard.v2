#include "iio_command.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include "iio_packet.h"

IIOCommand::IIOCommand(std::string protocol, CommandType mode) {
  command_type_ = mode;
  request_ = std::make_shared<IIOPacket>();
  response_ = std::make_shared<IIOPacket>();
  protocol_ = absl::AsciiStrToLower(std::move(protocol));
  if (protocol_ == "rainbowc02glibc") {
    type_ = IIOType::kIIORBC02;
  } else if (protocol_ == "rainbowc02") {
    type_ = IIOType::kIIORBC02Obsolete;
  } else if (protocol_ == "rainbowa02") {
    type_ = IIOType::kIIORBA02;
  } else if (protocol_ == "xbmv3.0") {
    type_ = IIOType::kIIOXBM;
  } else if (protocol_ == "rainbowc") {
    type_ = IIOType::kIIORBC;
  } else if (protocol_ == "rainbowcrj45") {
    type_ = IIOType::kIIORBCRJ45;
  } else if (protocol_ == "rainbowb") {
    type_ = IIOType::kIIORBB;
  } else if (protocol_ == "rainbowa") {
    type_ = IIOType::kIIORBA;
  } else if (protocol_ == "lightninga") {
    type_ = IIOType::kIIOLightingA;
  } else if (protocol_ == "lightningb") {
    type_ = IIOType::kIIOLightingB;
  }
}

bool IIOCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string arg1, std::string arg2, std::string arg3, std::string arg4) {
  //根据不同的平台作下初始化
  switch (type_) {
    case IIOType::kIIORBC02:
    case IIOType::kIIORBC02Obsolete:
    case IIOType::kIIORBA02:
    case IIOType::kIIOXBM: {
      if (arg1 == "di") {
      } else if (arg1 == "do") {
      }
    } break;

    default:
      break;
  }
  spots_.push_back(spot);
  iioParams_.push_back({spot->id, std::move(arg1), std::move(arg2), std::move(arg3), std::move(arg4)});

  return true;
}

std::shared_ptr<ICommand> IIOCommand::Clone(std::variant<int64_t, double, std::string> &args) {
  std::shared_ptr<IIOCommand> cmdWr = std::make_shared<IIOCommand>(this->protocol_, CommandType::WriteCommand);
  cmdWr->board_ = this->board_;
  cmdWr->setting_ = args;
  for (auto &param : this->iioParams_) {
    cmdWr->iioParams_.push_back(param);
  }
  return cmdWr;
}