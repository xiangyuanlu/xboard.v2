#include "ctcc_dac_convert.h"

#include <nlohmann/json.hpp>

#include "smartdoor/http/http_dac_define.h"
#include "third_party/xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {
namespace dac_convert {

bool GetDoorInfo(const std::string& reID, AdvanceInfo& advanceInfo) {
  //   {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/get_doors"
  // }
  if (reID.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::GET_DOORS;
  return true;
}

bool GetDoorState(const std::string& reID, AdvanceInfo& advanceInfo) {
  //   {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/get_doors"
  // }
  if (reID.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::GET_DOOR_STATE;
  return true;
}

bool GetDoorParam(const std::string& reID, AdvanceInfo& advanceInfo) {
  //   {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/get_doors"
  // }
  if (reID.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::GET_DOORPARA;
  return true;
}

bool GetDoorCard(const std::string& reID, AdvanceInfo& advanceInfo) {
  //   {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/get_doors"
  // }
  if (reID.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::GET_CARD;
  return true;
}

bool AddUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/add_card",
  //     "requestBody": {
  //         "card_no": "288939465111",
  //         "password": "1234",
  //         "user_name": "zhangsan",
  //         "card_flag": 0,
  //         "group_no": 0,
  //         "door": [
  //             1,
  //             2
  //         ]
  //     }
  // }
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return false;
  auto oneCard = setInfo.Device.SDoorAuthData.front();
  //卡号必须由数字组成

  //需要是适配多张卡同时添加
  HttpDACCard addCard;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::ADD_CARD;

  auto& oneCard = setInfo.Device.SDoorAuthData.front();
  addCard.door.push_back(atoi(oneCard.DoorNo.c_str()));
  addCard.user_name = "admin";
  addCard.password = "123456";
  addCard.card_flag = CardFlag::NORMAL;
  addCard.group_no = 0;  //默认0号
  addCard.card_no = oneCard.CardCode;
  advanceInfo.body = xpack102::json::encode(addCard);
  return true;
}

bool RemoveUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/delete_card",
  //     "requestBody": {
  //         "card_no": "288939465111"
  //     }
  // }
  //需要是适配多张卡同时删除，需要发多个删除指令
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::DEL_CARD;
  DelCard delCard;
  // todo
  delCard.card_no = setInfo.Device.SDoorAuthData.front().CardCode;
  advanceInfo.body = xpack102::json::encode(delCard);
  return true;
}

bool SetDoorStateRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/set_door_state",
  //     "requestBody": [
  //         {
  //             "door": 1,
  //             "state": 1,
  //             "block": 0,
  //             "open_method": 0
  //         }（控制门1打开）
  //     ]
  // }
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::SET_DOOR_STATE;
  ControlDoors controls;
  for (auto& controlInfo : setInfo.Device.SDoorAuthData) {
    DoorInfo doorInfo;
    if (setInfo.ActionType == ActionTypeStr::OPEN)
      doorInfo.state = DoorState::OPEN;
    else if (setInfo.ActionType == ActionTypeStr::CLOSE)
      doorInfo.state = DoorState::CLOSE;

    doorInfo.open_method = OpenMetlod::PLATFORM;
    doorInfo.block = DoorBlock::NOT_BLOCK;
    doorInfo.door = std::atoi(controlInfo.DoorNo.c_str());
    controls.doorStates.push_back(doorInfo);
  }
  // advanceInfo.body = xpack102::json::encode(controls);
  auto strJS = xpack102::json::encode(controls);
  nlohmann::json js = nlohmann::json::parse(strJS);
  auto bodyJs = js["doorStates"];
  advanceInfo.body = bodyJs.dump();
  return true;
}

bool ResetRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/clean_device"
  // }
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::CLEAN_DEVICE;
  return true;
}

bool SetTimeGroup(const std::string& reID, int groupNo, AdvanceInfo& advanceInfo) {
  //   {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/set_timegroup",
  //     "requestBody": {
  //         "group_no": 0,
  //         "week": [
  //             1,
  //             2,
  //             3,
  //             4,
  //             5,
  //             6,
  //             7
  //         ],
  //         "timezone": [
  //             {
  //                 "begin": "08:00",
  //                 "end": "12:00"
  //             },
  //             {
  //                 "begin": "14:00",
  //                 "end": "21:00"
  //             }
  //         ]
  //     }
  // }
  if (reID.empty() || groupNo < 0) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::SET_TIME_GROUP;
  TimeGroup timeGroup;
  TimeZone timeZone;
  timeZone.begin = "00:00";
  timeZone.end = "23:59";
  timeGroup.group_no = groupNo;
  timeGroup.week = {1, 2, 3, 4, 5, 6, 7};
  timeGroup.timezone.push_back(timeZone);
  advanceInfo.body = xpack102::json::encode(timeGroup);
  return true;
}

bool String2DoorInfo(const std::string& resp, HttpDacResponse<>& msg, std::vector<SDoor>& doorInfo) {
  nlohmann::json js = nlohmann::json::parse(resp);
  if (js.is_discarded() || !js.contains("data") || !js.contains("err_code") || !js.contains("err_msg")) {
    return false;
  }
  msg.err_code = js["err_code"].get<int>();
  if (msg.err_code != HTTP_DAC_SUCCESS) {
    return false;
  }
  msg.err_msg = js["err_msg"];
  auto jsData = js["data"];
  for (auto& doorData : jsData) {
    if (!doorData.contains("door_no") || !doorData.contains("door_name")) continue;
    SDoor smartDoorVal;
    smartDoorVal.CardType = 4;
    smartDoorVal.DoorType = "CARD";
    smartDoorVal.DoorNo = std::to_string(doorData["door_no"].get<int>());
    smartDoorVal.SmartDoorDes = doorData["door_name"];
    doorInfo.push_back(smartDoorVal);
  }
  return true;
}

void String2CardInfo(const std::string& resp, HttpDacResponse<>& msg, std::vector<SCardAuth>& cardInfo) {
  //看信息直接从配置文件获取
}

void String2CommandAck(const std::string& SUID, const std::string& deviceID, const std::string& resp,
                       SetSmartDoorAckInfo& ackInfo) {}

void DacRecord2SDoorEvent(const DacRecord& sourceData, SDoorEvent& targetData) {
  switch (sourceData.type) {
    case EnumRecordType::InvalidPassword:
    case EnumRecordType::SwipeFalied:
      targetData.EventType = DacEventType::UNKNOWN_CARD;
      break;
    case EnumRecordType::SwipeAndPassword:
      targetData.EventType = EnumDirection::Enter == sourceData.direction ? DacEventType::SWIPE_ENTRY_SUCCESS
                                                                          : DacEventType::SWIPE_EXIT_SUCCESS;
      break;
    case EnumRecordType::ButtonOpen:
      targetData.EventType = DacEventType::BUTTON_EXIT;
      break;
    case EnumRecordType::PasswordOpen:
      targetData.EventType = DacEventType::PASSWORD_ENTRY;
      break;
    case EnumRecordType::RemoteOpen:
      targetData.EventType =
          EnumDirection::Enter == sourceData.direction ? DacEventType::REMOTE_OPEN : DacEventType::REMOTE_CLOSE;
      break;
    // case EnumRecordType::RobotOpen:
    // case EnumRecordType::RebotClose:
    // case EnumRecordType::HumanFaceOpen:
    default:
      targetData.EventType = DacEventType::OTHER;
      break;
  }
  // TODO:CardCode、CardNumber和card_no的转换
  targetData.CardCode = sourceData.card_no;
  targetData.CardNumber = sourceData.card_no;

  targetData.DoorNo = std::to_string(sourceData.door);
  targetData.EventTime = sourceData.time;
  targetData.EventDesc = sourceData.desc;
}

void DacAlarm2SDoorEvent(const DacAlarm& sourceData, SDoorEvent& targetData) {
  switch (sourceData.type) {
    case EnumAlarmType::OpenTimeout:
      targetData.EventType = DacEventType::TIMEOUT_NO_CLOSE;
      break;
    case EnumAlarmType::OpenIllegal:
      targetData.EventType = DacEventType::ILLEGAL_ENTRY;
      break;
    // case EnumAlarmType::FireAlarm:
    // case EnumAlarmType::CaseOpened:
    default:
      targetData.EventType = DacEventType::OTHER;
      break;
  }
  targetData.DoorNo = std::to_string(sourceData.door);
  targetData.EventTime = sourceData.time;
  targetData.EventDesc =
      AlarmState::Begin == sourceData.state ? "发生" + sourceData.alm_desc : sourceData.alm_desc + "结束";
}

}  // namespace dac_convert
}  // namespace xboard
}  // namespace xbrother