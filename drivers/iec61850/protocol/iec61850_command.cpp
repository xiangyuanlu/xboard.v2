#include "iec61850_command.h"

#include <absl/strings/numbers.h>

#include <iostream>

#include "../iec61850_board.h"

IEC61850Command::IEC61850Command(CommandType mode) { command_type_ = mode; }

std::shared_ptr<ICommand> IEC61850Command::Clone(
    std::variant<int64_t, double, std::string>& val) {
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

  auto board = this->board_.lock();
  if (board == nullptr) {
    return kStatusNoBoard;
  }
  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  auto& model = iec61850_board->model;

  // 2. 得到测点的值类型，并获取值
  auto iec61850spot = std::static_pointer_cast<iec61850WriteSpot>(spots_[0]);
  MmsValue* mmsVal = nullptr;
  std::cout << "iec61850spot type = " << iec61850spot->valueType << std::endl;

  if (iec61850spot->valueType == "bool") {
    std::cout << "val type = " << this->val.index() << std::endl;
    // val's type is always std::string
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      if (val_string == "0") {
        mmsVal = MmsValue_newBoolean(false);
      } else {
        mmsVal = MmsValue_newBoolean(true);
      }
    }
  } else if (iec61850spot->valueType == "float") {
    std::cout << "val type = " << iec61850spot->valueType << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newFloat(std::stof(val_string));
    }
  } else if (iec61850spot->valueType == "float64") {
    std::cout << "val type = " << iec61850spot->valueType << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      // mmsVal = MmsValue_newFloat(std::stof(val_string));
    }
  } else if (iec61850spot->valueType == "int") {
    std::cout << "val type = " << iec61850spot->valueType << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newInteger(std::stoi(val_string));
    }
  } else if (iec61850spot->valueType == "int64") {
    std::cout << "val type = " << iec61850spot->valueType << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newIntegerFromInt64(
          std::strtoll(val_string.c_str(), NULL, 10));
    }
  } else if (iec61850spot->valueType == "string") {
    std::cout << "val type = " << iec61850spot->valueType
              << "  val:" << std::get<2>(val) << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newMmsString(val_string.c_str());
    }
  } else if (iec61850spot->valueType == "vstring") {
    std::cout << "val type = " << iec61850spot->valueType
              << "  val:" << std::get<2>(val) << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newVisibleString(val_string.c_str());
    }
  } else if (iec61850spot->valueType == "bstring") {
    std::cout << "val type = " << iec61850spot->valueType
              << "  val:" << std::get<2>(val) << std::endl;
    if (this->val.index() == 2) {
      std::string val_string = std::get<2>(val);
      mmsVal = MmsValue_newBitString(std::stoi(val_string));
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
