#pragma once
#include <string>

#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

#define GET_DOORS "dac/get_doors"
#define GET_DOOR_STATE "dac/get_door_state"
#define GET_DOORPARA "dac/get_doorpara"
#define GET_CARD "dac/get_cards"
#define SET_DOOR_STATE "dac/set_door_state"
#define ADD_CARD "dac/add_card"
#define DEL_CARD "dac/delete_card"
#define GET_EVENT "dac/get_event"
#define CLEAN_DEVICE "dac/clean_device"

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

struct RequestBodyByID {
  std::string resource_id;  //测点ID
  XPACK(O(resource_id));
};

struct AddCard {
  std::string card_no;    //门禁IC卡号
  std::string password;   //密码
  std::string user_name;  //卡号使用者用户名
  CardFlag card_flag;     //卡号标记：0-正常；1-停用
  int group_no;           //时间组号
  std::vector<int> door;  //有进出权限的门列表。下标从1开始
  XPACK(O(card_no, password, user_name, card_flag, group_no, door));
};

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

template <typename T>
struct RequestBodyByData {
  std::string resource_id;  //测点ID
  T data;                   //数据
  XPACK(O(resource_id, data));
};

// template <typename T>
// struct SmartDoorCommRequest {
//   std::string param;  //参数，这里填写reid
//   std::string url;    //地址url，这里填写请求地址
//   T requestBody;      //请求参数放这里
//   XPACK(O(param, url, requestBody));
// };
struct SmartDoorCommRequest {
  std::string param;        //参数，这里填写reid
  std::string url;          //地址url，这里填写请求地址
  std::string requestBody;  //请求参数放这里
  XPACK(O(param, url, requestBody));
};

// 1、获取门信息
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/get_doors",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门信息测点id)
// 	}
// }
// using GetSmartDoorReq = SmartDoorCommRequest<RequestBodyByID>;
using GetSmartDoorReq = SmartDoorCommRequest;

// 2、获取门状态
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/get_door_state",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门状态测点id)
// 	}
// }
// using GetSmartDoorStateReq = SmartDoorCommRequest<RequestBodyByID>;
using GetSmartDoorStateReq = SmartDoorCommRequest;

// 3、获取门配置
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/get_doorpara",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门配置测点id)
// 	}
// }
// using GetSmartDoorConfigReq = SmartDoorCommRequest<RequestBodyByID>;
using GetSmartDoorConfigReq = SmartDoorCommRequest;

// 4、获取门禁卡
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/get_cards",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门禁卡测点id)
// 	}
// }
// using GetCardInfoReq = SmartDoorCommRequest<RequestBodyByID>;
using GetCardInfoReq = SmartDoorCommRequest;

// 5、控制门禁开关
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/set_door_state",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门禁开关测点id),
// “data”:
// [
// {"door": 1,"state":1,"block": 0,"open_method":0}（控制门1打开）
// ]
// 	}
// }
// using ControlDoorReq = SmartDoorCommRequest<RequestBodyByData<ControlDoor>>;
using ControlDoorReq = SmartDoorCommRequest;

// 6、添加卡
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/add_card",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(添加卡测点id),
// “data”:
// {
// "card_no":"288939465111",
// "password":"1234",
// "user_name":"zhangsan",
// "card_flag":0,
// "group_no":0,
// "door":[1,2]
// }
// 	}
// }
// using AddCardReq = SmartDoorCommRequest<RequestBodyByData<AddCard>>;
using AddCardReq = SmartDoorCommRequest;

// 7、删除卡
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/delete_card",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(删除卡测点id),
// “data”:
// {
// “card_no”:"288939465111"
// }
// 	}
// }
// using DelCardReq = SmartDoorCommRequest<RequestBodyByData<DelCard>>;
using DelCardReq = SmartDoorCommRequest;

// 8、获取门禁事件
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/get_event",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门禁事件测点id)
// 	}
// }
// using GetSmartDoorEventReq = SmartDoorCommRequest<RequestBodyByID>;
using GetSmartDoorEventReq = SmartDoorCommRequest;

// 9、门禁初始化
// {
// 	"param":"xxx"(board_id),
// 	"url":"dac/clean_device",
// 	"requestBody":
// 	{
// 		"resource_id":"xxx"(门禁初始化测点id)
// 	}
// }
// using InitSmartDoorReq = SmartDoorCommRequest<RequestBodyByID>;
using InitSmartDoorReq = SmartDoorCommRequest;

}  // namespace xboard
}  // namespace xbrother