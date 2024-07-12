

#pragma once
#include <nlohmann/json.hpp>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

class ActionTypeStr {
 public:
  constexpr static const char* OPEN = "OPEN";
  constexpr static const char* CLOSE = "CLOSE";
  constexpr static const char* RESET = "RESET";
  constexpr static const char* ADDUSER = "ADDUSER";
  constexpr static const char* REMOVEUSER = "REMOVEUSER";
};

//智能门禁事件类型
enum class DacEventType {
  OTHER = 0,                    //其他
  SWIPE_ENTRY_SUCCESS = 1,      //刷卡进门成功
  SWIPE_EXIT_SUCCESS = 2,       //刷卡出门成功
  BUTTON_EXIT = 3,              //按钮出门
  REMOTE_OPEN = 4,              //遥控开门
  REMOTE_CLOSE = 5,             //遥控关门
  PASSWORD_ENTRY = 6,           //密码开门
  ALARM_RESET = 9,              //解除警报
  ENTRY_DENIED = 10,            //进门被拒
  EXIT_DENIED = 11,             //出门被拒
  UNKNOWN_CARD = 12,            //未知卡
  TIMEOUT_NO_CLOSE = 13,        //超时未关门
  ILLEGAL_ENTRY = 14,           //非法开门
  ILLEGAL_TIME_ZONE_CARD = 15,  //非法时区卡
};

//配置
struct DacConf {
  short cardType;               //门禁卡读卡字节数，即卡号长度
  int cardCycle_s;              //检查卡过期的时间周期(秒)
  int eventCycle_ms;            //事件查询周期(毫秒)
  int defaultTimeGroup;         //默认使用的时间组，将被设置为全天可用
  std::string defaultUser;      //默认卡用户名
  std::string defaultPwd;       //默认卡密码
  std::set<std::string> deviceType;  //标识哪些设备类型是门禁控制器
  XPACK(O(cardType, cardCycle_s, eventCycle_ms, defaultTimeGroup, defaultUser, defaultPwd, deviceType));
};

//门
struct SDoor {
  short CardType;            //门禁卡读卡字节数
  std::string DoorNo;        //门编号
  std::string DoorType;      //智能门禁类型
  std::string SmartDoorDes;  //门禁设备描述

  XPACK(X(F(ATTR), DoorType, CardType, DoorNo, SmartDoorDes));
};

//卡(智能门禁授权信息)
struct SCardAuth {
  std::string DoorNo;      //门编号，本质是short，可以为空
  std::string CardNumber;  //卡序号，在一个智能门禁控制设备内唯一，本质是long，可以为空
  std::string CardCode;   //智能卡卡号，在一个智能门禁控制设备内唯一
  std::string StartDate;  //授权开始时间
  std::string EndDate;    //授权结束时间
  std::string OtherData;  //采用指纹、身份证验证的其他识别信息

  SCardAuth() = default;
  SCardAuth(const nlohmann::json& args)
      : DoorNo(args["DoorNo"]),
        CardNumber(args["CardNumber"]),
        CardCode(args["CardCode"]),
        StartDate(args["StartDate"]),
        EndDate(args["EndDate"]),
        OtherData(args["OtherData"]) {}

  XPACK(X(F(ATTR), DoorNo, CardNumber, CardCode, StartDate, EndDate, OtherData));
};

//门事件
struct SDoorEvent {
  DacEventType EventType;  //智能门禁事件类型
  std::string CardNumber;  //卡序号，在一个智能门禁控制设备内唯一，可以为空
  std::string CardCode;    //智能卡卡号，在一个智能门禁控制设备内唯一
  std::string DoorNo;      //门编号，可以为空
  std::string SerialNo;   //智能门禁事件序号
  std::string DeviceID;   //智能门禁设备编码
  std::string EventTime;  //事件发生时间
  std::string EventDesc;  //事件描述

  SDoorEvent() = default;
  SDoorEvent(const nlohmann::json& args)
      : EventType(DacEventType(args["EventType"].get<int>())),
        CardNumber(args["CardNumber"]),
        CardCode(args["CardCode"]),
        DoorNo(args["DoorNo"]),
        DeviceID(args["DeviceID"]),
        EventTime(args["EventTime"]),
        EventDesc(args["EventDesc"]) {}

  XPACK(O(EventType, CardNumber, CardCode, DoorNo, SerialNo, DeviceID, EventTime, EventDesc));
};

}  // namespace xboard
}  // namespace xbrother