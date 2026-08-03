#include "board_state.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <board.h>
#include <log/log.h>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <map>
#include <thread>
#include <vector>

#include "spot_value_manager.h"

BoardState::BoardState() {}
void BoardState::UpdateParam(const std::string& params) {
  std::map<std::string, std::string> paramMap = absl::StrSplit(params, absl::ByAnyChar(";="), absl::SkipEmpty());
  std::lock_guard<std::mutex> lock(state_mutex_);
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
XbrotherStatus BoardState::Value() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  return xSts_;
}

void BoardState::StopCollet() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  xStsPrev_ = xSts_;
  xSts_ = XbrotherStatus::StopCollect;
}
void BoardState::StartCollect() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  xSts_ = xStsPrev_;
  if (xStsPrev_ == XbrotherStatus::StopCollect) {
    xSts_ = XbrotherStatus::UnKown;
  }
}
void BoardState::virDevInterrupt() {
  // 维护期内由用户主动操作引起的连接断开，不应改写 board 状态触发上报
  if (inMaintenance_.load()) return;
  std::lock_guard<std::mutex> lock(state_mutex_);
  xSts_ = XbrotherStatus::CommunicationError;
}

void BoardState::virDevNormal() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  xSts_ = XbrotherStatus::UnKown;
}

void BoardState::SetMaintenance(bool flag) { inMaintenance_.store(flag); }

bool BoardState::IsInMaintenance() const { return inMaintenance_.load(); }

bool BoardState::IsEnableValueRule() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  return enableValueRule_;
}

void BoardState::SetCommandState(const std::string& resId, Command& cmd) {
  const int tm_wait_up_sts = 500;
  // 多个采集线程会并发进入本函数：先在锁内快照配置，后续对 xSts_/errorcmd_
  // 的修改都在同一把 state_mutex_ 临界区内完成；sleep、日志和 SpotValueManager
  // 读写均在锁外执行，避免扩大锁竞争或在持锁时阻塞。
  InterruptRule rule;
  bool enableValueRule;
  std::vector<double> errValues;
  int errSpotCount;
  int cfgNum;
  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (xSts_ == XbrotherStatus::StopCollect) return;  //停止采集的状态下不对板卡状态做更新
    rule = rule_;
    enableValueRule = enableValueRule_;
    errValues = errValues_;
    errSpotCount = errSpotCount_;
    cfgNum = CfgNum_;
  }
  if ((cmd.cmdSts_ & 0xff) == 0) {
    //采集数据正常
    bool cmdNormal = false;  //本条命令的结果是否满足板卡恢复 Normal 的规则
    switch (rule) {
      case InterruptRule::IRTCommandError:
      case InterruptRule::IRTCommandFailed: {
        // errNum_ 与 errorcmd_ 的组合更新放到下方 state_mutex_ 临界区内
        cmdNormal = true;
      } break;
      case InterruptRule::IRTSpotError: {
        auto board = cmd.board_.lock();
        int errNum = 0;
        for (auto& c : board->read_commands_) {
          Command& command = dynamic_cast<Command&>(*c);
          int sts = command.cmdSts_ & 0xff;
          if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
            errNum += command.spots_.size();
          }
        }
        errNum_ = errNum;
        if (errNum == 0) {
          cmdNormal = true;
        }
      } break;
      default:
        break;
    }

    if (enableValueRule) {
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
          for(auto &errValue : errValues){
            if (std::abs(errValue - tmpValue) < epsion) {
            errCount++;
            abnormalSpot.push_back(s->resource_id);
            break;
            }
          }
        }
      }
      std::vector<SpotValue> allSpotVal;
      SpotValueManager::Instance().GetValue(allSpot, allSpotVal);
      XbrotherStatus prevSts;
      XbrotherStatus newSts;
      if (errCount < errSpotCount) {
        // 对应的测点要标记异常状态
        SpotValueManager::Instance().GetValue(abnormalSpot,
                                              abnormalSpotValList);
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
        {
          std::lock_guard<std::mutex> lock(state_mutex_);
          prevSts = xSts_;
          if (cmdNormal && xSts_ != XbrotherStatus::StopCollect) {
            errNum_.store(0);
            xSts_ = XbrotherStatus::Normal;  //板卡要恢复通讯正常
          }
          newSts = xSts_;
        }
      } else {
        // 所有测点设置为异常
        for (auto& val : allSpotVal) {
          val.reason = cmd.reason_;
          val.status = XbrotherStatus::CommunicationError;
        }
        {
          std::lock_guard<std::mutex> lock(state_mutex_);
          prevSts = xSts_;
          if (xSts_ != XbrotherStatus::StopCollect) {
            xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
          }
          newSts = xSts_;
        }
      }
      // 每次的测点都有可能变化，需要实时更新
      if (prevSts != newSts) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
      }

      // 每次的测点都有可能变化，需要实时更新
      SpotValue brdVal;
      brdVal.resource_id = resId;
      brdVal.timestamp = std::time(nullptr);
      brdVal.value = std::to_string((int)newSts);
      brdVal.status = newSts;
      brdVal.reason = cmd.reason_;
      SpotValueManager::Instance().AddValue(brdVal, allSpotVal);
    } else {
      XbrotherStatus prevSts;
      XbrotherStatus newSts;
      {
        std::lock_guard<std::mutex> lock(state_mutex_);
        prevSts = xSts_;
        if (cmdNormal) {
          errNum_.store(0);
          // 锁内 erase(key) + empty，替代原先无锁的 find+erase；
          // 只有当所有异常通信命令都恢复后才能将设备置为 Normal
          errorcmd_.erase(cmd.id_);
          if (errorcmd_.empty() && xSts_ != XbrotherStatus::StopCollect) {
            xSts_ = XbrotherStatus::Normal;  //板卡要恢复通讯正常
          }
        }
        newSts = xSts_;
      }
      if (prevSts != newSts) {
        std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
        SpotValue brdVal;
        brdVal.resource_id = resId;
        brdVal.timestamp = std::time(nullptr);
        brdVal.value = std::to_string((int)newSts);
        brdVal.status = newSts;
        std::vector<SpotValue> spotVal;
        std::vector<std::string> allSpot;
        auto& spots = cmd.spots_;
        for (auto& s : spots) {
          allSpot.push_back(s->resource_id);
        }
        SpotValueManager::Instance().GetValue(allSpot, spotVal);
        brdVal.reason = XbrotherComReason::OK;
        SpotValueManager::Instance().AddValue(brdVal, spotVal);
      }
    }
  } else {
    int sts = cmd.cmdSts_ & 0xff;
    switch (rule) {
      case InterruptRule::IRTCommandError:  //通信异常(1:发送失败 ,2:返回数据格式不正确 3:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
          XbrotherStatus prevSts;
          XbrotherStatus newSts;
          int errNumNow;
          {
            std::lock_guard<std::mutex> lock(state_mutex_);
            errorcmd_.insert(cmd.id_);
            errNumNow = ++errNum_;
            prevSts = xSts_;
            if (errNumNow >= cfgNum && xSts_ != XbrotherStatus::StopCollect) {
              xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            }
            newSts = xSts_;
          }
          if (errNumNow > cfgNum) {
            if (errNumNow % 100 == 0) Error("brd:{} -> cmd:{} collect failed,failed count:{} ? maxCount:{}", resId, cmd.id_, errNumNow, cfgNum);
          } else {
            Error("brd:{} -> cmd:{} collect failed,failed count:{} ? maxCount:{}", resId, cmd.id_, errNumNow, cfgNum);
          }
          if (prevSts != newSts) {
            std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
            SpotValue brdVal;
            brdVal.resource_id = resId;
            brdVal.timestamp = std::time(nullptr);
            brdVal.value = std::to_string((int)newSts);
            brdVal.status = newSts;
            std::vector<SpotValue> spotVal;
            brdVal.reason = cmd.reason_;
            SpotValueManager::Instance().AddValue(brdVal, spotVal);
            Info("board {} interupt", resId);
          }
        }
        break;
      case InterruptRule::IRTCommandFailed:  //命令不回报(1:发送失败 ,2:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse)) {
          XbrotherStatus prevSts;
          XbrotherStatus newSts;
          int errNumNow;
          {
            std::lock_guard<std::mutex> lock(state_mutex_);
            errorcmd_.insert(cmd.id_);
            errNumNow = ++errNum_;
            prevSts = xSts_;
            if (errNumNow >= cfgNum && xSts_ != XbrotherStatus::StopCollect) {
              xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            }
            newSts = xSts_;
          }
          if (errNumNow > cfgNum) {
            if (errNumNow % 100 == 0) Error("brd:{} cmd:{} collect failed,failed count:{} , maxCount:{}", resId, cmd.id_, errNumNow, cfgNum);
          } else {
            Error("brd:{} cmd:{} collect failed,failed count:{} , maxCount:{}", resId, cmd.id_, errNumNow, cfgNum);
          }
          if (prevSts != newSts) {
            std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
            SpotValue brdVal;
            brdVal.resource_id = resId;
            brdVal.timestamp = std::time(nullptr);
            brdVal.value = std::to_string((int)newSts);
            brdVal.status = newSts;
            std::vector<SpotValue> spotVal;
            brdVal.reason = cmd.reason_;
            SpotValueManager::Instance().AddValue(brdVal, spotVal);
            Info("board {} interupt", resId);
          }
        }
        break;
      case InterruptRule::IRTSpotError: {
        auto board = cmd.board_.lock();
        int errNum = 0;
        int precentage = board->spotByIdx_.size() * cfgNum / 100;
        for (auto& c : board->read_commands_) {
          Command& command = dynamic_cast<Command&>(*c);
          int sts = command.cmdSts_ & 0xff;
          if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) || (sts == CommandStatus::kStatusResponseErr)) {
            errNum += command.spots_.size();
          }
        }
        errNum_ = errNum;

        if (errNum >= precentage) {
          XbrotherStatus prevSts;
          XbrotherStatus newSts;
          {
            std::lock_guard<std::mutex> lock(state_mutex_);
            errorcmd_.insert(cmd.id_);
            prevSts = xSts_;
            if (xSts_ != XbrotherStatus::StopCollect) {
              xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            }
            newSts = xSts_;
          }
          Error("board:{}  collect failed,failed spots count:{} > maxCount:{}", resId, errNum, precentage);
          if (prevSts != newSts) {
            std::this_thread::sleep_for(std::chrono::milliseconds(tm_wait_up_sts));
            SpotValue brdVal;
            brdVal.resource_id = resId;
            brdVal.timestamp = std::time(nullptr);
            brdVal.value = std::to_string((int)newSts);
            brdVal.status = newSts;
            std::vector<SpotValue> spotVal;
            brdVal.reason = cmd.reason_;
            SpotValueManager::Instance().AddValue(brdVal, spotVal);
            Info("board {} interupt", resId);
          }
        }
      } break;
      default:
        break;
    }
  }
}
