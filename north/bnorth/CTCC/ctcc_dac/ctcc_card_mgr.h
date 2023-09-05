#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include "ctcc_dac_define.h"

namespace xbrother {
namespace xboard {
class CTCCCardMgr {
 public:
  CTCCCardMgr() = default;
  ~CTCCCardMgr() = default;

 public:
  bool Init();
  bool Start();
  bool Stop();
  bool AddCard(const std::string &deviceID, const SCardAuth &card);
  bool DelCard(const std::string &deviceID, const std::string &cardCode);
  bool UpdateCard(const std::string &deviceID, const SCardAuth &card);
  bool GetCard(const std::string &deviceID, const std::string &cardCode, SCardAuth &card);
  bool ParseFromFile();
  bool GetAllCardFromDeviceID(const std::string &deviceID, std::vector<SCardAuth> &cardList);

 private:
  void ExpiredCradCheck();
  bool Save2File();
  time_t GetNearesExpiedTime();  //获取一个最近的过期时间
  bool RemoveExpiedCard();

 private:
  // id = deviceID+"-"+cardCode
  std::mutex m_cardOpMtx;
  std::mutex m_checkMtx;
  std::condition_variable m_checkVar;  //运行状态条件变量

  const std::string m_filePath = "/home/xbrother/app/xtemplate/norths/CTCCBNorth/smartdoor_card.json";
  std::unordered_map<std::string, SCardAuth> m_id2Card;
  std::thread m_cardCheckThread;  //卡过期检测
  std::atomic<bool> m_runFlag;    //运行状态。如果为false，停止所有活动
};
}  // namespace xboard
}  // namespace xbrother