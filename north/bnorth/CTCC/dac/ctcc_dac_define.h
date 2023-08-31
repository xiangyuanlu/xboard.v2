

#pragma once
#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

//配置
struct DacConf {
  short cardType;               //门禁卡读卡字节数，即卡号长度
  int cardCycle_s;              //检查卡过期的时间周期(秒)
  int eventCycle_ms;            //事件查询周期(毫秒)
  std::set<int> deviceHLTypes;  //标识哪些设备类型是门禁控制器
  XPACK(O(cardType, cardCycle_s, eventCycle_ms, deviceHLTypes));
};

enum class ActionType {
  OPEN,
  CLOSE,
  RESET,
  ADDUSER,
  REMOVEUSER,
};

enum class OpenMetlod {
  PLATFORM = 0,  //平台开门
  ROBOT = 2,     //机器开门
  AI = 3,        //人脸识别开门
};

enum class DoorState {
  CLOSE = 0,     //关门
  OPEN,          //开门
  NORMAL_OPEN,   //常开
  NORMAL_CLOSE,  //常关
};

enum class DoorBlock {
  NOT_BLOCK = 0,  //解除封锁
  BLOCK,          //封锁
};

enum class CardFlag {
  NORMAL = 0,  //正常
  DISABLE,     //停用
};

//门
struct SDoor {
  short CardType;            //门禁卡读卡字节数
  short DoorNo;              //门编号
  std::string DoorType;      //智能门禁类型
  std::string SmartDoorDes;  //门禁设备描述

  XPACK(X(F(ATTR), DoorType, CardType, DoorNo, SmartDoorDes));
};

//卡(智能门禁授权信息)
struct SCardAuth {
  short DoorNo;           //门编号
  long CardNumber;        //卡序号，在一个智能门禁控制设备内唯一
  std::string CardCode;   //智能卡卡号，在一个智能门禁控制设备内唯一
  std::string StartDate;  //授权开始时间
  std::string EndDate;    //授权结束时间
  std::string OtherData;  //采用指纹、身份证验证的其他识别信息
  XPACK(X(F(ATTR), DoorNo, CardNumber, CardCode, StartDate, EndDate, OtherData));
};

//门事件
struct SDoorEvent {
  long CardNumber;        //卡序号，在一个智能门禁控制设备内唯一
  short EventType;        //智能门禁事件类型
  short DoorNo;           //门编号
  std::string SerialNo;   //智能门禁事件序号
  std::string DeviceID;   //智能门禁设备编码
  std::string EventTime;  //事件发生时间
  std::string CardCode;   //智能卡卡号，在一个智能门禁控制设备内唯一
  std::string EventDes;   //事件描述
  XPACK(O(SerialNo, DeviceID, EventType, EventTime, EventTime, CardNumber, CardCode, DoorNo, EventDes));
};

}  // namespace xboard
}  // namespace xbrother