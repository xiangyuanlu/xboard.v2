
#include "universe_command.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>

#include "log/log.h"
#include "universe_packet.h"
UniverseCommand::UniverseCommand(std::string id, const std::string& param, const std::string& transParam) : cmdID_(id) {
  args_ = absl::StrSplit(param, absl::ByAnyChar(";；="), absl::SkipEmpty());
  std::map<std::string, std::string> tranArgs = absl::StrSplit(transParam, absl::ByAnyChar(";；="), absl::SkipEmpty());
  for (const auto& m : tranArgs) {
    args_.emplace(m);
  }

  request_ = std::make_shared<UniversePacket>();
  response_ = std::make_shared<UniversePacket>();

  command_type_ = CommandType::ReadCommand;

  if (absl::StartsWith(id, "X")) {
    command_type_ = CommandType::WriteCommand;
  }
}
UniverseCommand::UniverseCommand(const UniverseCommand& cmd, int spotSize) {
  cmdID_ = cmd.cmdID_;
  args_ = cmd.args_;
  spotSize_ = spotSize;
  if (spotSize_ < 0) {
    spotSize_ = 4;
  }
  request_ = std::make_shared<UniversePacket>();
  response_ = std::make_shared<UniversePacket>();

  command_type_ = CommandType::ReadCommand;

  if (absl::StartsWith(cmdID_, "X")) {
    command_type_ = CommandType::WriteCommand;
  }

  for (auto flow : cmd.flows_) {
    flows_.push_back(flow);
  }
}
UniverseCommand::~UniverseCommand() {}
const std::string& UniverseCommand::ID() const { return cmdID_; }

void UniverseCommand::AddFlow(const std::vector<std::string>& args) {
  if (args.size() < 4) {
    flows_.emplace_back(std::make_shared<UniverseFlow>(args_, args[1], args[2], ""));
  } else {
    flows_.emplace_back(std::make_shared<UniverseFlow>(args_, args[1], args[2], args[3]));
  }
}

const std::vector<std::shared_ptr<UniverseFlow>>& UniverseCommand::Flows() {
  if (command_type_ == CommandType::WriteCommand) {
    for (auto flow : flows_) {
      flow->UpdateArg("$?", spotVal_);
    }
  }

  return flows_;
}

bool UniverseCommand::TryPushSpot(std::shared_ptr<Spot> spot, const std::string& cmdId, const std::string& offsetTxt, int size) {
  if (std::stoi(cmdId) != std::stoi(cmdID_)) {
    return false;
  }

  bool allDigital = true;
  for (int i = 0; i < offsetTxt.size(); i++) {
    if (offsetTxt[i] < '0' || offsetTxt[i] > '9') {
      allDigital = false;
      break;
    }
  }
  if (allDigital) {
    int offsetVal = 0;
    if (!absl::SimpleAtoi(offsetTxt, &offsetVal)) {
      offsetVal = 0;
    }
    std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

    parser->RecaculateParam(offsetVal * 8, size);
    spotCmdMap_[spot->resource_id] = "";
  } else {
    std::shared_ptr<BinarySpotParser> parser = std::dynamic_pointer_cast<BinarySpotParser>(spot->spot_parser_);

    parser->RecaculateParam(0, size);
    spotCmdMap_[spot->resource_id] = offsetTxt;
  }

  spots_.push_back(spot);
  return true;
}

bool UniverseCommand::Writable() { return command_type_ == CommandType::WriteCommand; }

std::shared_ptr<ICommand> UniverseCommand::Clone(std::variant<int64_t, double, std::string>& args) {
  std::string wrVal;
  if (spots_.size() > 0) {
    Spot& spot = *spots_[0];  //字节长度

    wrVal.resize(spotSize_);
    std::variant<int64_t, double, std::string> val = args;
    if (args.index() == 2) {
      std::string inTxt = std::get<2>(args);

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

    if (spots_[0]->spot_parser_->Parse((uint8_t*)wrVal.data(), spotSize_, val)) {
      auto cmdNew = std::make_shared<UniverseCommand>(*this, spotSize_);
      cmdNew->spotVal_ = wrVal;
      cmdNew->board_ = board_;
      return cmdNew;
    }
  }

  return nullptr;
}