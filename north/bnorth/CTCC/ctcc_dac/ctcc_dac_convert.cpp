#include "ctcc_dac_convert.h"

#include "smartdoor/http/http_dac_define.h"
#include "third_party/xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {
namespace dac_convert {
void AddUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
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
  HttpDACCard addCard;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::ADD_CARD;
  auto oneCard = setInfo.Device.SDoorAuthData.front();
  addCard.door.push_back(oneCard.DoorNo);
  addCard.user_name = "admin";
  addCard.password = "admin";
  addCard.card_flag = CardFlag::NORMAL;
  addCard.group_no = 0;  //默认0号
  addCard.card_no = std::to_string(oneCard.CardNumber);
  advanceInfo.body = xpack102::json::encode(addCard);
}
void OpenRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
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
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::SET_DOOR_STATE;
  ControlDoors controls;
  for (auto& controlInfo : setInfo.Device.SDoorAuthData) {
    DoorInfo doorInfo;
    doorInfo.state = DoorState::OPEN;
    doorInfo.open_method = OpenMetlod::PLATFORM;
    doorInfo.block = DoorBlock::NOT_BLOCK;
    doorInfo.door = controlInfo.DoorNo;
    controls.doorStates.push_back(doorInfo);
  }
  advanceInfo.body = xpack102::json::encode(controls);
}
void CloseRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::SET_DOOR_STATE;
  ControlDoors controls;
  for (auto& controlInfo : setInfo.Device.SDoorAuthData) {
    DoorInfo doorInfo;
    doorInfo.state = DoorState::OPEN;
    doorInfo.open_method = OpenMetlod::PLATFORM;
    doorInfo.block = DoorBlock::NOT_BLOCK;
    doorInfo.door = controlInfo.DoorNo;
    controls.doorStates.push_back(doorInfo);
  }
  advanceInfo.body = xpack102::json::encode(controls);
}
void ResetRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/clean_device"
  // }
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::ADD_CARD;
  advanceInfo.body = "";
}
void RemoveUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //     {
  //     "param": "xxx"(门禁控制器设备resource_id),
  //     "url": "dac/delete_card",
  //     "requestBody": {
  //         "card_no": "288939465111"
  //     }
  // }
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::ADD_CARD;
  DelCard delCard;
  // todo
  delCard.card_no = "";
  advanceInfo.body = xpack102::json::encode(delCard);
  ;
}

void String2DoorInfo(const std::string& deviceID, const std::string& resp, SmartDoorDevice& doorInfo) {
  nlohmann::json js = nlohmann::json::parse(resp);
  if (js.is_discarded() || !js.contains("data")) {
    // Error("bnorth: param error!");
    return;
  }
  doorInfo.ID = deviceID;
  auto jsData = js["data"];
  doorInfo.DoorMaxNo = std::to_string(jsData.size());

  for (auto& doorData : jsData) {
    if (!doorData.contains("door_no") || !doorData.contains("door_name")) continue;
    SDoor smartDoorVal;
    smartDoorVal.CardType = 4;
    smartDoorVal.DoorType = "CARD";
    smartDoorVal.DoorNo = doorData["door_no"];
    smartDoorVal.SmartDoorDes = doorData["door_name"];
    doorInfo.SmartDoorValue.push_back(smartDoorVal);
  }
}
void String2DoorInfo(const std::string& deviceID, const std::string& resp, SmartDoorDevice& doorInfo) {
  nlohmann::json js = nlohmann::json::parse(resp);
  if (js.is_discarded() || !js.contains("data")) {
    // Error("bnorth: param error!");
    return;
  }
  doorInfo.ID = deviceID;
  auto jsData = js["data"];
  doorInfo.DoorMaxNo = std::to_string(jsData.size());

  for (auto& doorData : jsData) {
    if (!doorData.contains("door_no") || !doorData.contains("door_name")) continue;
    SDoor smartDoorVal;
    smartDoorVal.CardType = 4;
    smartDoorVal.DoorType = "CARD";
    smartDoorVal.DoorNo = doorData["door_no"];
    smartDoorVal.SmartDoorDes = doorData["door_name"];
    doorInfo.SmartDoorValue.push_back(smartDoorVal);
  }
}

void String2CommandAck(const std::string& SUID, const std::string& deviceID, const std::string& resp,
                       SetSmartDoorAckInfo& ackInfo) {}

}  // namespace dac_convert
}  // namespace xboard
}  // namespace xbrother