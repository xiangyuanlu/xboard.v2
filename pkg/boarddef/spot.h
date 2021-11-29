//
// Created by zhangyongchang on 2019/7/1.
//

#ifndef XBROTHER_SPOT_H
#define XBROTHER_SPOT_H
namespace xbrother {
enum XbrotherStatus : unsigned char {
  CommunicationError, Normal, Higher, AbnormalValue, Lower, ErrorData, Confirm, Event, StopCollect = 30
};

enum XbrotherValueType : unsigned char {
  VInt = 1, VFloat, VString
};

//1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char {
  SAnalog = 1, SDigit, SControl, SAlarm, SConfig
};

} // namespace xbrother
#endif //XBROTHER_SPOT_H
