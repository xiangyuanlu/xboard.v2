#include "board_state.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <board.h>
#include <log/log.h>

#include <iostream>
#include <map>
#include <vector>
#include <chrono>

#include "spot_value_manager.h"

BoardState::BoardState() {}
void BoardState::UpdateParam(const std::string& params) {
  std::map<std::string, std::string> paramMap = absl::StrSplit(params, absl::ByAnyChar(";="), absl::SkipEmpty());

  int ruleVal = 1;

  if (absl::SimpleAtoi(paramMap["status_rule"], &ruleVal)) {
    if (ruleVal == 1) {
      rule_ = InterruptRule::IRTCommandError;
    } else if (ruleVal == 2) {
      rule_ = InterruptRule::IRTCommandFailed;
    } else if (ruleVal == 3) {
      rule_ = InterruptRule::IRTSpotError;
    }
  }

  int num = 5;
  if (absl::SimpleAtoi(paramMap["param"], &num)) {
    CfgNum_ = num;
    if (CfgNum_ < 1) {
      CfgNum_ = 1;
    }
  }

  int enableValueRule = 0;
  enableValueRule_ = false;
  if (absl::SimpleAtoi(paramMap["value_rule"], &enableValueRule)) {
    enableValueRule_ = enableValueRule == 1;
  }

  std::vector<std::string> vecValue = absl::StrSplit(paramMap["abnormal_value"], absl::ByAnyChar(",，"), absl::SkipEmpty());
  errValues_.clear();
  for(auto &strValue : vecValue){
    double errValue;
    if (absl::SimpleAtod(strValue, &errValue)) {
      errValues_.push_back(errValue);
    }
  }

  int errSpotCount;
  if (absl::SimpleAtoi(paramMap["spot_count"], &errSpotCount)) {
    errSpotCount_ = errSpotCount;
    if (errSpotCount_ < 0) {
      errSpotCount_ = 1;
    }
  }
}
XbrotherStatus BoardState::Value() { return xSts_; }

void BoardState::StopCollet() {
  xStsPrev_ = xSts_;
  xSts_ = XbrotherStatus::StopCollect;
  Info("board StopCollet xStsPrev_:{} xSts_:{}", xStsPrev_, xSts_);
}
void BoardState::StartCollect() {
  Info("board StartCollect xStsPrev_:{} xSts_:{}", xStsPrev_, xSts_);
  xSts_ = xStsPrev_;
  if (xStsPrev_ == XbrotherStatus::StopCollect) {
    xSts_ = XbrotherStatus::UnKown;
  }
}
void BoardState::virDevInterrupt() {
  // 维护期内由用户主动操作引起的连接断开，不应改写 board 状态触发上报
  if (inMaintenance_.load()) return;
  xSts_ = XbrotherStatus::CommunicationError;
  Info("board virDevInterrupt xSts_:{}", xSts_);
}

void BoardState::virDevNormal() {
  xSts_ = XbrotherStatus::UnKown;
  Info("board virDevNormal xSts_:{}", xSts_);
}

void BoardState::SetMaintenance(bool flag) { inMaintenance_.store(flag); }

bool BoardState::IsInMaintenance() const { return inMaintenance_.load(); }

bool BoardState::IsEnableValueRule() { return enableValueRule_; }

void BoardState::SetCommandState(const std::string& resId, Command& cmd) {
  if (xSts_ == XbrotherStatus::StopCollect) return;  //停止采集的状态下不对板卡状态做更新
  const int tm_wait_up_sts = 500;
  if ((cmd.cmdSts_ & 0xff) == 0) {
    auto prevSts = xSts_;  //采集数据正常
    auto tempStatus = xSts_;
    switch (rule_) {
      case InterruptRule::IRTCommandError:
      case InterruptRule::IRTCommandFailed: {
        errNum_ = 0;
        tempStatus = XbrotherStatus::Normal;
        /*auto prevSts = xSts_;
        xSts_ = XbrotherStatus::Normal;  //板卡要恢复通讯正常
        if (prevSts != xSts_) {
          SpotValue brdVal;
          brdVal.resource_id = resId;
          brdVal.timestamp = std::time(nullptr);
          brdVal.value = std::to_string((int)xSts_);
          brdVal.status = xSts_;
          std::vector<SpotValue> spotVal;
          SpotValueManager::Instance().AddValue(brdVal, spotVal);
        }*/
      } break;
      case InterruptRule::IRTSpotError: {
        auto board = cmd.board_.lock();
        errNum_ = 0;
        for (auto& c : board->read_commands_) {
          Command& command = dynamic_cast<Command&>(*c);
          int sts = command.cmdSts_ & 0xff;
          if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
            errNum_ += command.spots_.size();
          }
        }
        if (errNum_ == 0) {
          tempStatus = XbrotherStatus::Normal;
          /*auto prevSts = xSts_;
          xSts_ = XbrotherStatus::Normal;  //板卡要恢复通讯正常
          if (prevSts != xSts_) {
            SpotValue brdVal;
            brdVal.resource_id = resId;
            brdVal.timestamp = std::time(nullptr);
            brdVal.value = std::to_string((int)xSts_);
            brdVal.status = xSts_;
            std::vector<SpotValue> spotVal;
            SpotValueManager::Instance().AddValue(brdVal, spotVal);
          }*/
        }
      } break;
      default:
        break;
    }

    if (enableValueRule_) {
      auto board = cmd.board_.lock();
      int errCount = 0;
      std::vector<std::string> abnormalSpot;
      std::vector<std::string> allSpot;
      std::vector<SpotValue> abnormalSpotValList;
      for (auto& c : board->read_commands_) {
        Command& command = dynamic_cast<Command&>(*c);
        auto& spots = command.spots_;
        double tmpValue = 1e-5;
        for (auto& s : spots) {
          allSpot.push_back(s->resource_id);
          auto result = s->lastValue_;
          switch (result.index()) {
            case 0:
              tmpValue = static_cast<float>(std::get<0>(result));
              break;
            case 1:
              tmpValue = std::get<1>(result);
              break;
            case 2:
              double srcValue;
              if (absl::SimpleAtod(std::get<2>(result), &srcValue)) {
                tmpValue = srcValue;
              }
              break;
          }
          double epsion = 1e-5;  // 0.00001
          for(auto &errValue : errValues_){
            if (std::abs(errValue - tmpValue) < epsion) {
            errCount++;
            abnormalSpot.push_back(s->resource_id);
            break;
            }
          }
        }
      }
      // auto prevSts = xSts_;
      std::vector<SpotValue> allSpotVal;
      SpotValueManager::Instance().GetValue(allSpot, allSpotVal, false);
      if (errCount < errSpotCount_) {
        // 对应的测点要标记异常状态
        SpotValueManager::Instance().GetValue(abnormalSpot,
                                              abnormalSpotValList, false);
        for (auto& val : abnormalSpotValList) {
          val.status = XbrotherStatus::CommunicationError;
          auto it = std::find_if(allSpotVal.begin(), allSpotVal.end(),
                                 [val](const SpotValue& spot) -> bool {
                                   return val.resource_id == spot.resource_id;
                                 });
          if (it != allSpotVal.end()) {
            it->status = XbrotherStatus::CommunicationError;
          }
        }
        auto prevSts = xSts_;
        xSts_ = tempStatus;  //板卡要恢复通讯正常
        if (prevSts != xSts_) {
          Info("board sts changed:{} xStsPrev_:{} xSts_:{}", resId, prevSts, xSts_);
        }
      } else {
        // 所有测点设置为异常
        for (auto& val : allSpotVal) {
          val.reserve1 = cmd.reason_;
          val.status = XbrotherStatus::CommunicationError;
        }
        auto prevSts = xSts_;
        xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
        if (prevSts != xSts_) {
          Info("board sts changed:{} xStsPrev_:{} xSts_:{}", resId, prevSts, xSts_);
        }
      }
      // 每次的测点都有可能变化，需要实时更新
      if (prevSts != xSts_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
      }
      SpotValue brdVal;
      brdVal.resource_id = resId;
      brdVal.timestamp = std::time(nullptr);
      brdVal.value = std::to_string((int)xSts_);
      brdVal.status = xSts_;
      brdVal.reserve1 = cmd.reason_;
      SpotValueManager::Instance().AddValue(brdVal, allSpotVal);
    } else {
      if (tempStatus == XbrotherStatus::Normal) {
        auto it = errorcmd_.find(cmd.id_);
        if (it != errorcmd_.end()) {
          errorcmd_.erase(it);
        }
        // 只有当所有的异常通信的命令正常后才能将设备恢复
        if (errorcmd_.size() == 0) {
          xSts_ = tempStatus;  //板卡要恢复通讯正常
        } else {
          Info("board:{} cmd:{} recover, wait other error commands count:{}", resId, cmd.id_, errorcmd_.size());
        }
      }
      if (prevSts != xSts_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
        SpotValue brdVal;
        brdVal.resource_id = resId;
        brdVal.timestamp = std::time(nullptr);
        brdVal.value = std::to_string((int)xSts_);
        brdVal.status = xSts_;
        std::vector<SpotValue> spotVal;
        std::vector<std::string> allSpot;
        auto& spots = cmd.spots_;
        for (auto& s : spots) {
          allSpot.push_back(s->resource_id);
        }
        SpotValueManager::Instance().GetValue(allSpot, spotVal, false);
        brdVal.reserve1 = XbrotherComReason::OK;
        SpotValueManager::Instance().AddValue(brdVal, spotVal);
        Info("board sts changed:{} xStsPrev_:{} xSts_:{}", resId, prevSts, xSts_);
      }
    }
  } else {
    int sts = cmd.cmdSts_ & 0xff;
    switch (rule_) {
      case InterruptRule::IRTCommandError:  //通信异常(1:发送失败 ,2:返回数据格式不正确 3:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
          errorcmd_.insert(cmd.id_);
          errNum_++;
          // if (errNum_ > CfgNum_) {
          //   if (errNum_ % 100 == 0)
          //   Error("brd:{} -> cmd:{} collect failed,failed count:{} ? maxCount:{}", resId, cmd.id_, errNum_, CfgNum_);
          // } else {
          //   Error("brd:{} -> cmd:{} collect failed,failed count:{} ? maxCount:{}", resId, cmd.id_, errNum_, CfgNum_);
          // }
          if (errNum_ >= CfgNum_) {
            auto prevSts = xSts_;
            xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            if (prevSts != xSts_) {
              std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
              SpotValue brdVal;
              brdVal.resource_id = resId;
              brdVal.timestamp = std::time(nullptr);
              brdVal.value = std::to_string((int)xSts_);
              brdVal.status = xSts_;
              std::vector<SpotValue> spotVal;
              brdVal.reserve1 = cmd.reason_;
              SpotValueManager::Instance().AddValue(brdVal, spotVal);
              Info("board {} interupt prevSts:{}  xSts_:{}  count:{}  maxCount:{}", resId, prevSts, xSts_, errNum_, CfgNum_);
            }
          }
        }
        break;
      case InterruptRule::IRTCommandFailed:  //命令不回报(1:发送失败 ,2:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse)) {
          errorcmd_.insert(cmd.id_);
          errNum_++;
          // if (errNum_ > CfgNum_) {
          //   if (errNum_ % 100 == 0) Error("brd:{} cmd:{} collect failed,failed count:{} , maxCount:{}", resId, cmd.id_, errNum_, CfgNum_);
          // } else {
          //   Error("brd:{} cmd:{} collect failed,failed count:{} , maxCount:{}", resId, cmd.id_, errNum_, CfgNum_);
          // }
          if (errNum_ >= CfgNum_) {
            auto prevSts = xSts_;
            xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            if (prevSts != xSts_) {
              std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
              SpotValue brdVal;
              brdVal.resource_id = resId;
              brdVal.timestamp = std::time(nullptr);
              brdVal.value = std::to_string((int)xSts_);
              brdVal.status = xSts_;
              std::vector<SpotValue> spotVal;
              brdVal.reserve1 = cmd.reason_;
              SpotValueManager::Instance().AddValue(brdVal, spotVal);
              Info("board {} interupt prevSts:{} xsts_:{}", resId, prevSts, xSts_);
            }
          }
        }
        break;
      case InterruptRule::IRTSpotError: {
        auto board = cmd.board_.lock();
        errNum_ = 0;
        int precentage = board->spotByIdx_.size() * CfgNum_ / 100;
        for (auto& c : board->read_commands_) {
          Command& command = dynamic_cast<Command&>(*c);
          int sts = command.cmdSts_ & 0xff;
          if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
            errNum_ += command.spots_.size();
          }
        }

        if (errNum_ >= precentage) {
          errorcmd_.insert(cmd.id_);
          // Error("board:{}  collect failed,failed spots count:{} > maxCount:{}", resId, errNum_, precentage);
          auto prevSts = xSts_;
          xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
          if (prevSts != xSts_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
            SpotValue brdVal;
            brdVal.resource_id = resId;
            brdVal.timestamp = std::time(nullptr);
            brdVal.value = std::to_string((int)xSts_);
            brdVal.status = xSts_;
            std::vector<SpotValue> spotVal;
            brdVal.reserve1 = cmd.reason_;
            SpotValueManager::Instance().AddValue(brdVal, spotVal);
            Info("board interupt:{} xStsPrev_:{} xSts_:{}", resId, prevSts, xSts_);
          }
        }
      } break;
      default:
        break;
    }
  }
}
