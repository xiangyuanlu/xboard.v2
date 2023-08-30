#pragma once
#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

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

struct HttpDACCard {
  std::string card_no;    //门禁IC卡号
  std::string password;   //密码
  std::string user_name;  //卡号使用者用户名
  CardFlag card_flag;     //卡号标记：0-正常；1-停用
  int group_no;           //时间组号
  std::vector<int> door;  //有进出权限的门列表。下标从1开始
  XPACK(O(card_no, password, user_name, card_flag, group_no, door));
};

struct HttpDACDoor {};

struct DelCard {
  std::string card_no;  //卡号
  XPACK(O(card_no));
};

struct ControlDoor {
  int door;                //门编号(门id)
  DoorState state;         //开关状态，0-关闭；1-开启；2-常开；3-常闭
  DoorBlock block;         //封锁状态：0-解除封锁；1-封锁
  OpenMetlod open_method;  //开门方式：0-平台开门（缺省值）；2-机器开门；3-人脸识别开门，
  XPACK(O(door, state, block, open_method));
};

}  // namespace xboard
}  // namespace xbrother