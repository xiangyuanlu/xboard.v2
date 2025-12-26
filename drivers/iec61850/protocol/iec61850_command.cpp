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
  return command;
}

// 这里写控制逻辑
int IEC61850Command::DO(int sts) {
  std::cout << "---in control---" << std::endl;

  auto board = this->board_.lock();
  if (board == nullptr) {
    return kStatusNoBoard;
  }
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);
  auto& model = iec61850_board->model;

  // 2. 得到测点的值类型，并获取值
  auto iec61850spot = std::dynamic_pointer_cast<iec61850WriteSpot>(spots_[0]);
  MmsValue* mmsVal = nullptr;
  switch (iec61850spot->valueType) {
    case 1: {
      std::string val_string = std::get<2>(val);
      Info("control 61850 spot value {}", val_string);
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      std::variant<int64_t, double, std::string> result;
      if (val_string == "1") {
        result = (int64_t)1;
      } else {
        result = (int64_t)0;
      }
      int64_t rV = 0;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            rV = std::get<0>(result);
          } break;
          case 1: {
            rV = std::get<1>(result);
          } break;
          case 2: {
            rV = std::stoi(std::get<2>(result));
          } break;
        }
      } else {
        Error("fail to trasform spot {}", iec61850spot->resource_id);
      }
      Info("control 61850 spot transform value {}", rV);
      if (rV == 0) {
        mmsVal = MmsValue_newBoolean(false);
      } else {
        mmsVal = MmsValue_newBoolean(true);
      }

        break;
    }
    case 2: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      mmsVal = MmsValue_newInteger(std::stoi(std::get<2>(result)));

      break;
    }
    case 3: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      std::string ret = std::get<2>(result);
      mmsVal = MmsValue_newIntegerFromInt64(
          std::strtoll(ret.c_str(), NULL, 10));

      break;
    }
    case 4: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      mmsVal = MmsValue_newFloat(std::stof(std::get<2>(result)));
      break;
    }
    case 5: {
      std::string val_string = std::get<2>(val);
       // mmsVal = MmsValue_newFloat(std::stof(val_string));
       break;
    }
    case 6: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      std::string ret = std::get<2>(result);
      mmsVal = MmsValue_newMmsString(ret.c_str());
      break;
    }
    case 7: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      std::string ret = std::get<2>(result);
      mmsVal = MmsValue_newVisibleString(ret.c_str());
      break;
    }
    case 8: {
      std::string val_string = std::get<2>(val);
      std::variant<int64_t, double, std::string> result = val_string;
      if (TransfuncWr(board, iec61850spot, result)) {
        switch (result.index()) {
          case 0: {
            double rV = std::get<0>(result);
            result = rV;
          } break;
          case 1: {
            double rV = std::get<1>(result);
            result = rV;
          } break;
        }
      }
      mmsVal = MmsValue_newBitString(std::stoi(std::get<2>(result)));
      break;
    }

    default:
      break;
  }
  if (mmsVal == nullptr) return kStatusSkiped;

  // 3. 进行控制
  int result = streamFunc(model, iec61850spot->ref, mmsVal, iec61850spot->id);

  MmsValue_delete(mmsVal);
  if (result) {
    return kStatusOK;
  } else {
    return kStatusSendFail;
  }
}

bool Transfunc(std::shared_ptr<Board> board, iec61850ReadSpot& spotinfo, std::variant<int64_t, double, std::string>& result) {
  if (spotinfo.mode < 0) return true;

  if (spotinfo.mode == 0) {
    if (board != nullptr) {
      auto [val, rc] = board->calcExpr->Compute(
          spotinfo.transformFunc, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
              // switch (result.index()) {
              //   case 0:
              //     return static_cast<double>(std::get<0>(result));

              //   case 1:
              //     return std::get<1>(result);

              //   case 2:
              //     return 0.0;
              // }
            }
            return board->GetSpotValue(idx);
          });

      if (rc == 0) {
        result = val;
        return true;
      }

      return false;
    }
  } else if (spotinfo.mode == 1) {
    if (board != nullptr) {
      auto [val, rc] = board->calcLua->Compute(
          spotinfo.transformFunc, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
              // switch (result.index()) {
              //   case 0:
              //     return static_cast<double>(std::get<0>(result));

              //   case 1:
              //     return std::get<1>(result);

              //   case 2:
              //     return 0.0;
              // }
            }
            return board->GetSpotValue(idx);
          });

      if (rc == 0) {
        result = val;
        return true;
      }

      return false;
    }
  }

  return true;
}

bool TransfuncWr(std::shared_ptr<Board> board, std::shared_ptr<iec61850WriteSpot> spotinfo, std::variant<int64_t, double, std::string>& result) {
  if (spotinfo->mode < 0) return true;

  if (spotinfo->mode == 0) {
    if (board != nullptr) {
      auto [val, rc] = board->calcExpr->Compute(
          spotinfo->transformFunc, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
              // switch (result.index()) {
              //   case 0:
              //     return static_cast<double>(std::get<0>(result));

              //   case 1:
              //     return std::get<1>(result);

              //   case 2:
              //     return 0.0;
              // }
            }
            return board->GetSpotValue(idx);
          });

      if (rc == 0) {
        result = val;
        return true;
      }

      return false;
    }
  } else if (spotinfo->mode == 1) {
    if (board != nullptr) {
      auto [val, rc] = board->calcLua->Compute(
          spotinfo->transformFunc, [&](int idx) -> std::variant<int64_t, double, std::string> {
            if (idx == 0) {
              return result;
              // switch (result.index()) {
              //   case 0:
              //     return static_cast<double>(std::get<0>(result));

              //   case 1:
              //     return std::get<1>(result);

              //   case 2:
              //     return 0.0;
              // }
            }
            return board->GetSpotValue(idx);
          });

      if (rc == 0) {
        result = val;
        return true;
      }

      return false;
    }
  }

  return true;
}