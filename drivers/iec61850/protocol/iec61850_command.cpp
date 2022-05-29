#include "iec61850_command.h"

#include <absl/strings/numbers.h>

#include <iostream>

IEC61850Command::IEC61850Command(CommandType mode) { command_type_ = mode; }

std::shared_ptr<ICommand> IEC61850Command::Clone(std::variant<int64_t, double, std::string>& val) {
  auto command = std::make_shared<IEC61850Command>(command_type_);
  if (this->spots_.size() > 0) {
    auto spot = spots_[0];
    command->spots_.push_back(spot);
  }
  command->val = val;
  command->board_ = this->board_.lock();
  command->streamFunc = this->streamFunc;
  std::cout << command->val.index();
  return command;
}

// 这里写控制逻辑
int IEC61850Command::DO(int sts) {
  std::cout << "---in control---" << std::endl;
  // 1. 找到model
  // 这一个过程很复杂，先从command找到board，再从board找到agent，通过resource_id找到model
  // 其原因是board不是接口，否则直接就可以从board找到model的信息了
  auto board = this->board_.lock();
  if (board == nullptr) {
    return kStatusNoBoard;
  }
  auto agent = board->agent_.lock();
  if (agent == nullptr) {
    return kStatusNoBoard;
  }
  auto iec61850agent = std::dynamic_pointer_cast<IEC61850Agent>(agent);
  auto& model = iec61850agent->icdboard.modelPool.at(board->board_info_->resource_id);

  // 2. 得到测点的值类型，并获取值
  auto iec61850spot = std::static_pointer_cast<iec61850WriteSpot>(spots_[0]);
  MmsValue* mmsVal = nullptr;
  if (iec61850spot->valueType == "bool") {
    std::cout << "val type = " << this->val.index() << std::endl;
    // val's type is always std::string
    if (this->val.index() == 2) {
      std::string val_int = std::get<2>(val);
      if (val_int == "0") {
        mmsVal = MmsValue_newBoolean(false);
      } else {
        mmsVal = MmsValue_newBoolean(true);
      }
    }
  }

  if (mmsVal == nullptr) return kStatusSkiped;

  // 3. 进行控制
  int result = streamFunc(model, iec61850spot->ref, mmsVal);

  MmsValue_delete(mmsVal);
  if (result) {
    return kStatusOK;
  } else {
    return kStatusSendFail;
  }
}

bool IEC61850Command::installReportMap(std::string report, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  reportMap_[report].push_back(spotinfo);
  return true;
}

bool IEC61850Command::installSpotInfoMap(std::string resourceid, std::shared_ptr<iec61850ReadSpot> spotinfo) {
  spotinfoMap_[resourceid] = spotinfo;
  return true;
}
