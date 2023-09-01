#pragma once
#include <string>

#include "CTCC_message.h"
#include "ctcc_dac_define.h"
#include "smartdoor/abstract_dac.h"

namespace xbrother {
namespace xboard {
namespace dac_convert {
//请求报文转换
void AddUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
void OpenRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
void CloseRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
void ResetRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
void RemoveUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);

//恢复报文转换
void String2DoorInfo(const std::string& deviceID, const std::string& resp, SmartDoorDevice& doorInfo);
void String2CardInfo(const std::string& deviceID, const std::string& resp, SmartDoorDevice& doorInfo);
void String2CommandAck(const std::string& SUID, const std::string& deviceID, const std::string& resp,
                       SetSmartDoorAckInfo& ackInfo);

}  // namespace dac_convert

}  // namespace xboard
}  // namespace xbrother