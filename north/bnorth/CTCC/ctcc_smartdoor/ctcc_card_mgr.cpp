#include "ctcc_card_mgr.h"

#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>

#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {

bool CTCCCardMgr::Start() {
  if (m_runFlag) Stop();
  std::thread th(&CTCCCardMgr::ExpiredCradCheck, this);
  pthread_setname_np(th.native_handle(), "ExpiredCradCheck");
  m_cardCheckThread.swap(th);
  return true;
}

bool CTCCCardMgr::Stop() {
  m_runFlag = false;
  m_checkVar.notify_one();
  if (m_cardCheckThread.joinable()) m_cardCheckThread.join();
  return true;
}
bool CTCCCardMgr::AddCard(const std::string &deviceID, const SDoorAuthDataInfo &card) {
  //
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  m_id2Card[deviceID + "-" + card.CardCode] = card;
  Save2File();
  return true;
}
bool CTCCCardMgr::DelCard(const std::string &cardNo) {
  //
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  auto it = m_id2Card.find(cardNo);
  if (it != m_id2Card.end()) {
    m_id2Card.erase(it);
    Save2File();
    return true;
  }
  return false;
}
bool CTCCCardMgr::UpdateCard(const std::string &deviceID, const SDoorAuthDataInfo &card) {
  //
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  m_id2Card[deviceID + "-" + card.CardCode] = card;
  Save2File();
  return true;
}

bool CTCCCardMgr::GetCard(const std::string &cardNo, SDoorAuthDataInfo &card) {
  //
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  auto it = m_id2Card.find(cardNo);
  if (it != m_id2Card.end()) {
    card = it->second;
    return true;
  }
  return false;
}

bool CTCCCardMgr::RemoveExpiedCard() {
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  bool remove = false;
  auto curTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  for (auto it = m_id2Card.begin(); it != m_id2Card.end();) {
    auto timeStr = it->second.EndDate;
    auto timeStamp = xbrother::util::String2Timestamp(timeStr);
    if (curTime >= timeStamp) {
      it = m_id2Card.erase(it);
      remove = true;
    } else {
      ++it;
    }
  }
  return remove;
}

bool CTCCCardMgr::Save2File() {
  //
  nlohmann::json js;
  for (auto &[key, card] : m_id2Card) {
    nlohmann::json cardJS;
    cardJS["key"] = key;  //把key也存到文件
    cardJS["DoorNo"] = card.DoorNo;
    cardJS["CardNumber"] = card.CardNumber;
    cardJS["CardCode"] = card.CardCode;
    cardJS["StartDate"] = card.StartDate;
    cardJS["EndDate"] = card.EndDate;
    cardJS["OtherData"] = card.OtherData;
    js.push_back(cardJS);
  }

  std::ofstream outfile(m_filePath);
  outfile << std::setw(4) << js << std::endl;
  return true;
}
bool CTCCCardMgr::ParseFromFile() {
  //
  if (access(m_filePath.c_str(), F_OK) != F_OK) {
    return false;
  }

  nlohmann::json jsCfg;
  std::ifstream file(m_filePath);
  if (!file.is_open()) {
    return false;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      return false;
    }
    for (auto &cfg : jsCfg) {
      if (!cfg.contains("DoorNo") || !cfg.contains("CardNumber") || !cfg.contains("CardCode") ||
          !cfg.contains("StartDate") || !cfg.contains("EndDate") || !cfg.contains("OtherData")) {
        continue;
      }
      SDoorAuthDataInfo cardInfo;
      std::string key = cfg["key"];
      cardInfo.DoorNo = cfg["DoorNo"];
      cardInfo.CardNumber = cfg["CardNumber"];
      cardInfo.CardCode = cfg["CardCode"];
      cardInfo.EndDate = cfg["EndDate"];
      cardInfo.StartDate = cfg["StartDate"];
      cardInfo.OtherData = cfg["OtherData"];
      m_id2Card[key] = cardInfo;
    }
  } catch (const std::exception &e) {
    return false;
  }
  return true;
}

void CTCCCardMgr::ExpiredCradCheck() {
  while (m_runFlag) {
    if (RemoveExpiedCard()) Save2File();
    auto sleepTime = GetNearesExpiedTime();
    {
      std::unique_lock<std::mutex> lock(m_checkMtx);
      if (!m_runFlag) break;
      m_checkVar.wait_for(lock, std::chrono::seconds(sleepTime));
    }
  }
}

int CTCCCardMgr::GetNearesExpiedTime() {
  std::time_t nearesExpiedTime = std::numeric_limits<std::time_t>::max();
  auto curTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  for (auto &[key, card] : m_id2Card) {
    auto timeStamp = xbrother::util::String2Timestamp(card.EndDate);
    nearesExpiedTime = std::min(nearesExpiedTime, timeStamp);
  }

  auto sleepDuration = std::chrono::seconds(nearesExpiedTime - curTime);
  return curTime;
}

}  // namespace xboard
}  // namespace xbrother