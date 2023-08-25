#include "smartdoor_mgr.h"

#include <iostream>
// #include <nlohmann/json.hpp>

#include "third_party/xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {

int SmartDoorMgr::Init(INorthPlatform *pl) {
  //设置回调函数
  m_lssuedSmartfunc = [pl](const std::string &requestJson, std::string &response) {
    return pl->AdvanceRPCSouth(requestJson, response);
  };
  //创建循环获取事件线程
  std::thread event_loop(&SmartDoorMgr::LoopGetEvent, this);
  pthread_setname_np(event_loop.native_handle(), "LoopGetEvent");
  m_eventThread.swap(event_loop);
  return 0;
}

bool SmartDoorMgr::GetSmartDoor(const std::string &request, std::string &response) {
  //     {
  // 	"param":"xxx"(board_id),
  // 	"url":"dac/get_doors",
  // 	"requestBody":
  // 	{
  // 		"resource_id":"xxx"(门信息测点id)
  // 	}
  // }

  GetSmartDoorReq Req;
  RequestBodyByID ID;
  Req.param = request;  //这里是ReID
  Req.url = GET_DOORS;
  ID.resource_id = "0_3_1";
  Req.requestBody = xpack102::json::encode(ID);
  std::string strReq = xpack102::json::encode(Req);  // 结构体转json
  std::cout << "strReq:" << strReq << std::endl;
  m_lssuedSmartfunc(strReq, response);
  std::cout << "response:" << response << std::endl;
  return true;
}

bool SmartDoorMgr::ControlSmartDoor(const std::string &url, const std::string &request, std::string &response) {
  //     5、控制门禁开关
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
  ControlDoorReq Req;
  RequestBodyByData<ControlDoor> data;
  Req.param = request;  //这里是ReID
  Req.url = GET_DOORPARA;
  data.resource_id = request;
  data.data.door = 1;
  data.data.state = DoorState::OPEN;
  data.data.block = DoorBlock::NOT_BLOCK;
  data.data.open_method = OpenMetlod::PLATFORM;
  Req.requestBody = xpack102::json::encode(data);
  std::string strReq = xpack102::json::encode(Req);  // 结构体转json
  std::cout << "strReq:" << strReq << std::endl;
  m_lssuedSmartfunc(strReq, response);
  return true;
}

bool SmartDoorMgr::SetSmartDoor(const ActionType &type, const std::string &request, std::string &response) {
  switch (type) {
    case ActionType::OPEN: {
      ControlSmartDoor(GET_DOORPARA, request, response);
    } break;
    case ActionType::CLOSE: {
      ControlSmartDoor(GET_DOORPARA, request, response);
    } break;
    case ActionType::RESET:
      /* code */
      break;
    case ActionType::ADDUSER:
      /* code */
      break;
    case ActionType::REMOVEUSER:
      /* code */
      break;

    default:
      break;
  }

  return true;
}

bool SmartDoorMgr::AddICCard(const std::string &request, std::string &response) {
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
  AddCardReq Req;
  RequestBodyByData<AddCard> data;
  Req.param = request;  //这里是ReID
  Req.url = ADD_CARD;
  data.resource_id = request;
  data.data.card_no = "0123456";
  data.data.card_flag = CardFlag::NORMAL;
  data.data.group_no = 0;
  data.data.door = {1};
  data.data.password = "0123456";
  data.data.user_name = "xbrother";
  Req.requestBody = xpack102::json::encode(data);
  std::string strReq = xpack102::json::encode(Req);  // 结构体转json
  std::cout << "strReq:" << strReq << std::endl;
  m_lssuedSmartfunc(strReq, response);
  return true;
}

bool SmartDoorMgr::DelICCard(const std::string &request, std::string &response) {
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
  DelCardReq Req;
  RequestBodyByData<DelCard> data;
  Req.param = request;  //这里是ReID
  Req.url = DEL_CARD;
  data.resource_id = request;
  data.data.card_no = "0123456";
  Req.requestBody = xpack102::json::encode(data);
  std::string strReq = xpack102::json::encode(Req);  // 结构体转json
  std::cout << "strReq:" << strReq << std::endl;
  m_lssuedSmartfunc(strReq, response);
  return true;
}

void SmartDoorMgr::LoopGetEvent() {
  // 7、获取门禁事件
  // {
  // 	"param":"xxx"(board_id),
  // 	"url":"dac/get_event",
  // 	"requestBody":
  // 	{
  // 		"resource_id":"xxx"(门禁事件测点id)
  // 	}
  // }
}

bool SmartDoorMgr::InitSmartDoor(const std::string &request, std::string &response) {
  // 8、门禁初始化
  // {
  // 	"param":"xxx"(board_id),
  // 	"url":"dac/clean_device",
  // 	"requestBody":
  // 	{
  // 		"resource_id":"xxx"(门禁初始化测点id)
  // 	}
  // }
  InitSmartDoorReq Req;
  RequestBodyByID ID;
  Req.param = request;  //这里是ReID
  Req.url = CLEAN_DEVICE;
  ID.resource_id = request;
  Req.requestBody = xpack102::json::encode(ID);
  std::string strReq = xpack102::json::encode(Req);  // 结构体转json
  std::cout << "strReq:" << strReq << std::endl;
  m_lssuedSmartfunc(strReq, response);
  return true;
}
}  // namespace xboard
}  // namespace xbrother