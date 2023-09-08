#pragma once
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "ctcc_dac_define.h"

namespace xbrother {
namespace xboard {
using DelCradFunc = std::function<int(const std::string &, const std::string &)>;
class CTCCCardMgr {
 public:
  CTCCCardMgr() = default;
  ~CTCCCardMgr() = default;

 public:
  bool Init(const std::string &cfgPath);
  bool Start();
  bool Stop();
  bool AddCard(const std::string &deviceID, const SCardAuth &card);
  bool DelCard(const std::string &deviceID, const std::string &cardCode);
  bool UpdateCard(const std::string &deviceID, const SCardAuth &card);
  bool ClearCard(const std::string &deviceID);
  bool GetCard(const std::string &deviceID, const std::string &cardCode, SCardAuth &card);
  bool ValidCard(const std::string &deviceID, const std::string &cardCode, const std::string &doorNo);  //是否是有效卡
  bool ParseFromFile(const std::string &cfgPath);
  bool GetAllCardFromDeviceID(const std::string &deviceID, std::vector<SCardAuth> &cardList);
  void SetDelCardCallBack(DelCradFunc func);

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

  // const std::string m_filePath = "/home/xbrother/app/xtemplate/norths/CTCCBNorth/smartdoor_card.json";
  std::string m_filePath;
  std::unordered_map<std::string, SCardAuth> m_id2Card;
  std::thread m_cardCheckThread;  //卡过期检测
  std::atomic<bool> m_runFlag;    //运行状态。如果为false，停止所有活动
  DelCradFunc m_delCardFunc;
};
}  // namespace xboard
}  // namespace xbrother