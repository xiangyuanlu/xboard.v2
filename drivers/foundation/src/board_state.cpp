#include "board_state.h"

#include <vector>

#include "spot_value_manager.h"

BoardState::BoardState() {}
BoardState::BoardState(const std::string& params) {}
XbrotherStatus BoardState::Value() { return xSts_; }

void BoardState::StopCollet() {
  xStsPrev_ = xSts_;
  xSts_ = XbrotherStatus::StopCollect;
}
void BoardState::StartCollect() { xSts_ = xStsPrev_; }

void BoardState::SetCommandState(const std::string& resId, Command& cmd) {
  if (xSts_ == XbrotherStatus::StopCollect) return;  //停止采集的状态下不对板卡状态做更新
  if ((cmd.cmdSts_ & 0xff) == 0) {
    switch (rule_) {
      case InterruptRule::IRTCommandError:
      case InterruptRule::IRTCommandFailed: {
        errNum_ = 0;
        auto prevSts = xSts_;
        xSts_ = XbrotherStatus::Normal;  //板卡要恢复通讯正常
        if (prevSts != xSts_) {
          SpotValue brdVal;
          brdVal.resource_id = resId;
          brdVal.timestamp = std::time(nullptr);
          brdVal.value = "";
          brdVal.status = xSts_;
          std::vector<SpotValue> spotVal;
          SpotValueManager::Instance().AddValue(brdVal, spotVal);
        }
      } break;

      default:
        break;
    }
  } else if ((cmd.cmdSts_ & 0xff00) == 0x0100) {  //命令执行次数超限未完成

    int sts = cmd.cmdSts_ & 0xff;
    switch (rule_) {
      case InterruptRule::IRTCommandError:  //通信异常(1:发送失败 ,2:返回数据格式不正确 3:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse) ||
            (sts == CommandStatus::kStatusResponseErr)) {
          errNum_++;
          if (errNum_ >= CfgNum_) {
            auto prevSts = xSts_;
            xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
            if (prevSts != xSts_) {
              SpotValue brdVal;
              brdVal.resource_id = resId;
              brdVal.timestamp = std::time(nullptr);
              brdVal.value = "";
              brdVal.status = xSts_;
              std::vector<SpotValue> spotVal;
              SpotValueManager::Instance().AddValue(brdVal, spotVal);
            }
          }
        }
        break;
      case InterruptRule::IRTCommandFailed:  //命令不回报(1:发送失败 ,2:无回数据)
        if ((sts == CommandStatus::kStatusSendFail) || (sts == CommandStatus::kStatusNoResponse)) {
          errNum_++;
          if (errNum_ >= CfgNum_) {
            xSts_ = XbrotherStatus::CommunicationError;  //板卡通信异常
          }
        }
        break;

      default:
        break;
    }
  }
}