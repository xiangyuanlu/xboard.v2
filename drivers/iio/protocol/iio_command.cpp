#include "iio_command.h"

IIOCommand::IIOCommand(std::string protocol, IIOMode mode) : mode_(mode) {
  protocol_ = std::move(protocol);
  if (protocol_ == "rainbowC02glibc") {
    type_ = IIOType::kIIORBC02;
  } else if (protocol_ == "rainbowC02") {
    type_ = IIOType::kIIORBC02Obsolete;
  } else if (protocol_ == "rainbowA02") {
    type_ = IIOType::kIIORBA02;
  } else if (protocol_ == "XBMv3.0") {
    type_ = IIOType::kIIOXBM;
  } else if (protocol_ == "rainbowC") {
    type_ = IIOType::kIIORBC;
  } else if (protocol_ == "rainbowB") {
    type_ = IIOType::kIIORBB;
  } else if (protocol_ == "lightingA") {
    type_ = IIOType::kIIOLightingA;
  }
}

bool IIOCommand::TryPushSpot(std::shared_ptr<Spot> spot, std::string arg1, std::string arg2, std::string arg3,
                             std::string arg4) {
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
  iioParams_.push_back({spot->id, std::move(arg1), std::move(arg2), std::move(arg3), std::move(arg4)});

  return true;
}

std::shared_ptr<ICommand> IIOCommand::Clone(std::variant<int64_t, double, std::string> &args) { return nullptr; }