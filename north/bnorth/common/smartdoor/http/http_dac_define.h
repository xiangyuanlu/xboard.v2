#pragma once
#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

#define HTTP_DAC_SUCCESS 0

//门禁AdvanceRPCSouth请求URL
class DacRequestURL {
 public:
  constexpr static const char* GET_DOORS = "dac/get_doors";
  constexpr static const char* GET_DOORPARA = "dac/get_doorpara";
  constexpr static const char* GET_DOOR_STATE = "dac/get_door_state";
  constexpr static const char* SET_DOOR_STATE = "dac/set_door_state";

  constexpr static const char* GET_CARD = "dac/get_cards";
  constexpr static const char* ADD_CARD = "dac/add_card";
  constexpr static const char* DEL_CARD = "dac/delete_card";

  constexpr static const char* GET_EVENT = "dac/get_event";

  constexpr static const char* CLEAN_DEVICE = "dac/clean_device";

  constexpr static const char* GET_TIME_GROUP = "dac/get_timegroup";
  constexpr static const char* SET_TIME_GROUP = "dac/set_timegroup";
};

//本质是位值，映射到上层为枚举值
enum class OpenMode {
  OnlyCard = 0,         // 0-刷卡
  OnlyPassword = 1,     // 1-密码（门的密码）
  CardAndPassword = 2,  // 2-卡+密码（卡的密码）
  CardOrPassword = 3    // 3-卡或密码（门的密码）
};

enum class EnumDirection {
  Enter = 0,  //进门
  Exit = 1    //出门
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

enum class AlarmState {
  Begin = 0,  //开始
  End = 1     //结束
};

//枚举门禁事件类型
enum class EnumRecordType {
  InvalidPassword = -2,  // desc="密码无效", (此时 card_no、user_name 为空串"")
  SwipeFalied = -1,      // desc="刷卡失败", (此时 user_name 如无配置则为空串"")
  SwipeAndPassword = 0,  // desc = "刷卡/卡+密码开门"
  ButtonOpen = 1,        // desc = "按钮开门"(此时 card_no、user_name 为空串"")
  PasswordOpen = 2,      // desc = "密码开门" (此时 card_no、user_name  为空串"")
  RemoteOpen = 3,        // desc = "远程开门，指令发送方IP：[ip]" (此时 card_no、user_name 为空串"")
  RobotOpen = 11,        // desc = "机器人开门，指令发送方IP：[ip]" (此时 card_no、user_name 为空串"")
  RebotClose = 12,       // desc = "机器人关门，指令发送方IP：[ip]" (此时 card_no、user_name 为空串"")
  HumanFaceOpen = 13  // desc = "人脸识别开门，指令发送方IP：[ip] / 指令来自DI：[DI]” (此时 card_no、user_name 为空串"")
};

//枚举门禁告警类型
enum class EnumAlarmType {
  OpenTimeout = 0,  // alm_desc ="门开超时"
  OpenIllegal = 1,  // alm_desc = "异常开门"（包括暴力入侵）
  FireAlarm = 2,  // alm_desc ="发现火警"（如果是多门控制器，则只报第1个门。当北向接口出自门控器时，门编号一般就是1，
                  // 当北向接口出自门禁系统时，需要门禁系统上报的是：出现火警的门控器的第1个门 在系统中的编号）
  CaseOpened = 3  // alm_desc="机箱被打开"（此时门编号为0）
};

struct HttpDACCard {
  std::string card_no;    //门禁IC卡号(上层下发)
  std::string password;   //密码(4-10位的数字)
  std::string user_name;  //卡号使用者用户名
  CardFlag card_flag;     //卡号标记：0-正常；1-停用
  int group_no;           //时间组号
  std::vector<int> door;  //有进出权限的门列表。下标从1开始
  XPACK(O(card_no, password, user_name, card_flag, group_no, door));
};

struct HttpDACDoor {
  std::string password;   //密码
  std::string door_name;  //门的名称
  int door_no;            //门编号
  int keep_time;          //门开保持时间，单位秒
  int open_time;          //门开超时时间,单位秒
  int lock_err_cnt;       //卡封锁错误次数(连续刷多少次非法卡后门封卡)
  int slot_interval;      //非法卡刷卡间隔，单位秒
  int lock_time;          //卡封锁时间（封锁多长时间后自动解锁），单位秒
  OpenMode open_mode;     //开门模式
  int fire_signal_mode;   //火警信号：0-短路有效（缺省值），1-断路有效
};

struct DelCard {
  std::string card_no;  //卡号
  XPACK(O(card_no));
};

struct DoorInfo {
  int door;                //门编号(门id)
  DoorState state;         //开关状态，0-关闭；1-开启；2-常开；3-常闭
  DoorBlock block;         //封锁状态：0-解除封锁；1-封锁
  OpenMetlod open_method;  //开门方式：0-平台开门（缺省值）；2-机器开门；3-人脸识别开门，
  XPACK(O(door, state, block, open_method));
};

struct ControlDoors {
  std::vector<DoorInfo> doorStates;
  XPACK(O(doorStates));
};

struct TimeZone {
  std::string begin;
  std::string end;
  XPACK(O(begin, end));
};

struct TimeGroup {
  int group_no;                    //时间组号
  std::vector<int> week;           //授权星期数组
  std::vector<TimeZone> timezone;  //时段数组
  XPACK(O(group_no, week, timezone));
};

struct EventIndex {
  int record_index;
  int alarm_index;
  XPACK(O(record_index, alarm_index));
};

//门禁接口response
template <typename T = void>
struct HttpDacResponse {
  int err_code;
  std::string err_msg;
  T data;
  XPACK(O(err_code, err_msg, data));
};

template <>
struct HttpDacResponse<void> {
  int err_code;
  std::string err_msg;
  XPACK(O(err_code, err_msg));
};

//不需要解析的字段可以不列举

//门禁事件信息
struct DacRecord {
  // user_name;
  int index;                //序号
  int door;                 //门号
  EnumDirection direction;  //进出方向
  EnumRecordType type;      //事件类型
  std::string time;         //记录时间
  std::string card_no;      //卡号
  std::string desc;         //事件描述
  XPACK(O(index, time, card_no, door, direction, type, desc));
};

//门禁告警信息
struct DacAlarm {
  int index;             //序号
  int door;              //门号
  EnumAlarmType type;    //告警类型
  AlarmState state;      //告警状态
  std::string time;      //记录时间
  std::string alm_desc;  //告警描述
  XPACK(O(index, time, door, type, state, alm_desc));
};

// get_event data结构
struct DacEventData {
  int record_last_get;  //最后一次获取的刷卡记录的index
  int alarm_last_get;   //最后一次获取告警记录的index
  std::vector<DacRecord> record;
  std::vector<DacAlarm> alarm;
  XPACK(O(record_last_get, record, alarm_last_get, alarm));
};

}  // namespace xboard
}  // namespace xbrother