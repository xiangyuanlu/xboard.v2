/*电信集团门禁控制器业务
缓存B接口的卡信息，周期地检查卡是否过期并删除
周期地矫正授权组信息

直接提供对B接口访问的接口
*/
#pragma once

#include <thread>

#include "CTCC_message.h"
#include "ctcc_card_mgr.h"
#include "ctcc_dac_define.h"
#include "ctcc_dac_id_map.h"
#include "smartdoor/dac_mgr.h"

namespace xbrother {
namespace xboard {

class CTCCContext;

class CTCCDacMgr : public DacMgr {
 public:
  CTCCDacMgr() : m_context(nullptr), m_idMap(), m_runFlag(false) {}

  bool Init(CTCCContext* context);

  void Start();

  void Stop();

  void Clear();

 public:
  int GetAllDoor(DeviceList<SmartDoorDevice>& deviceList);

  bool SetSmartDoor(const SetSmartDoorInfo& reqInfo);

  bool GetSmartDoorUser(const GetSmartDoorUserInfo& reqInfo);

 private:
  void StartEventThreads();

  void StopEventThreads();

  void RunLoopEvent();

  void RunOneTimeEvent();

  void OnResourceReplaced(size_t);

  void OnRecvDacEvent(const AdvanceInfo& resp);

  bool SetSmartDoorInfo2AnvanceInfo(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);

  bool AdvanceInfo2SendDoorEventInfo(const AdvanceInfo& advanceInfo, SendDoorEventInfo& reqInfo);

  bool SetSmartDoorInfo2AddCard(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);

  bool SetSmartDoorInfo2RemoveCard(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);

  bool ValidCardNumber(const std::string& cardNumber);

  int DelExpiedCard(const std::string& deviceID, const std::string& cardNo);  //删除过期的卡

  void SetDefaultTimeGroup();  //设置一个默认的全天年时间组

  bool SetValidDoorState(const std::string& reID, const SetSmartDoorInfo& setInfo,
                         AdvanceInfo& advanceInfo);  //只对有效的报文设置门状态

 private:
  CTCCContext* m_context;

  CTCCDacIDMap m_idMap;
  CTCCCardMgr m_cardMgr;

  std::thread m_loopEventThread, m_onceEventThread;
  std::atomic<bool> m_runFlag;       //运行标识
  std::mutex m_runMtx;               //运行状态锁
  std::condition_variable m_runVar;  //运行状态条件变量

  std::size_t m_maxCardNumberSize;  //卡号字符串的最大长度
};

}  // namespace xboard
}  // namespace xbrother