#pragma once
#include <string>

#include "CTCC_message.h"
#include "ctcc_dac_define.h"
#include "smartdoor/abstract_dac.h"
#include "smartdoor/http/http_dac_define.h"

namespace xbrother {
namespace xboard {
namespace dac_convert {
/*******************获取请求**********************/
//获取所有门信息
bool GetDoorInfo(const std::string& reID, AdvanceInfo& advanceInfo);
//获取所有门状态
bool GetDoorState(const std::string& reID, AdvanceInfo& advanceInfo);
//获取所有门配置
bool GetDoorParam(const std::string& reID, AdvanceInfo& advanceInfo);
//获取门禁卡
bool GetDoorCard(const std::string& reID, AdvanceInfo& advanceInfo);

/*******************获取请求**********************/

/*******************设置请求**********************/
//添加卡
bool AddUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
//删除卡
bool RemoveUserRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
//设置门状态（开门、关门等）
bool SetDoorStateRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
//初始化门禁控制器
bool ResetRequest(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);
//指定一个groupNo,设置为全天开放
bool SetTimeGroup(const std::string& reID, int groupNo, AdvanceInfo& advanceInfo);
/*******************设置请求**********************/

//回复报文转换
bool String2DoorInfo(const std::string& resp, HttpDacResponse<>& msg, std::vector<SDoor>& doorInfo);
void String2CardInfo(const std::string& resp, HttpDacResponse<>& msg, std::vector<SCardAuth>& cardInfo);
void String2CommandAck(const std::string& SUID, const std::string& deviceID, const std::string& resp,
                       SetSmartDoorAckInfo& ackInfo);

//门禁事件和告警

void DacRecord2SDoorEvent(const DacRecord& sourceData, SDoorEvent& targetData);
void DacAlarm2SDoorEvent(const DacAlarm& sourceData, SDoorEvent& targetData);

}  // namespace dac_convert

}  // namespace xboard
}  // namespace xbrother