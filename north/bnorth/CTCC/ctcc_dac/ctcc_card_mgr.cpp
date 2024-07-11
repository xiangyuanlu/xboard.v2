#include "ctcc_card_mgr.h"

#include <sys/stat.h>
#include <unistd.h>

#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>

#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "third_party/xpack-1.0.2/json.h"
// #include "pkg/util/system/system.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {

void CTCCCardMgr::SetDelCardCallBack(DelCradFunc func) { m_delCardFunc = func; }
bool CTCCCardMgr::Init(const std::string &cfgPath) {
  m_runFlag = false;
  if (cfgPath.empty()) {
    m_filePath = "/xbrother/app/xtemplate/norths/CTCCBNorth";
    Error("bnorth:cfg path is empty,use default path", m_filePath);
  } else {
    m_filePath = cfgPath;
  }

  if (!ParseFromFile(m_filePath)) {
    Error("bnorth:parse card config file error");
    return false;
  }

  Info("bnroth:parse card info from {} success. card count = {}", m_filePath, m_id2Card.size());
  return true;
}

bool CTCCCardMgr::Start() {
  if (m_runFlag) return true;
  m_runFlag = true;
  std::thread th(&CTCCCardMgr::ExpiredCradCheck, this);
  pthread_setname_np(th.native_handle(), "ExpiredCradCheck");
  m_cardCheckThread.swap(th);
  return true;
}

bool CTCCCardMgr::Stop() {
  m_runFlag = false;
  m_checkVar.notify_one();
  if (m_cardCheckThread.joinable()) m_cardCheckThread.join();
  Info("bnorth: Stop ExpiredCradCheck.");
  return true;
}
bool CTCCCardMgr::AddCard(const std::string &deviceID, const SCardAuth &card) {
  //
  {
    std::unique_lock<std::mutex> lock(m_cardOpMtx);
    m_id2Card[deviceID + "-" + card.CardNumber] = card;
  }
  Save2File();
  m_checkVar.notify_one();
  Info("add deviceID={} ,card={} success", deviceID, xpack102::json::encode(card));
  return true;
}
bool CTCCCardMgr::DelCard(const std::string &deviceID, const std::string &cardID) {
  //
  bool find = false;
  {
    std::unique_lock<std::mutex> lock(m_cardOpMtx);
    auto it = m_id2Card.find(deviceID + "-" + cardID);
    find = it != m_id2Card.end();
    if (find) {
      m_id2Card.erase(it);
      Save2File();
    }
  }
  m_checkVar.notify_one();
  Info("del deviceID={} ,card={} success", deviceID, cardID);
  return find;
}
bool CTCCCardMgr::UpdateCard(const std::string &deviceID, const SCardAuth &card) {
  //
  {
    std::unique_lock<std::mutex> lock(m_cardOpMtx);
    m_id2Card[deviceID + "-" + card.CardNumber] = card;
  }
  Save2File();
  m_checkVar.notify_one();
  Info("update deviceID={} ,card={} success", deviceID, xpack102::json::encode(card));
  return true;
}

bool CTCCCardMgr::ClearCard(const std::string &deviceID) {
  {
    std::unique_lock<std::mutex> lock(m_cardOpMtx);
    for (auto it = m_id2Card.begin(); it != m_id2Card.end();) {
      auto localdid = it->first.substr(0, it->first.find("-"));
      if (localdid == deviceID) {
        it = m_id2Card.erase(it);
      } else {
        ++it;
      }
    }
  }
  Save2File();
  m_checkVar.notify_one();
  Info("clear deviceID={} card success", deviceID);
  return true;
}

bool CTCCCardMgr::GetCard(const std::string &deviceID, const std::string &cardID, SCardAuth &card) {
  //
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  auto it = m_id2Card.find(deviceID + "-" + cardID);
  if (it != m_id2Card.end()) {
    card = it->second;
    return true;
  }
  return false;
}

bool CTCCCardMgr::ValidCard(const std::string &deviceID, const std::string &cardID, const std::string &doorNo) {
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  auto it = m_id2Card.find(deviceID + "-" + cardID);
  if (it == m_id2Card.end()) return false;
  if (it->second.DoorNo != doorNo) return false;

  return true;
}

bool CTCCCardMgr::GetAllCardFromDeviceID(const std::string &deviceID, std::vector<SCardAuth> &cardList) {
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  for (auto &card : m_id2Card) {
    if (deviceID == card.first.substr(0, card.first.find("-"))) {
      cardList.push_back(card.second);
    }
  }
  return !cardList.empty();
}

bool CTCCCardMgr::RemoveExpiedCard() {
  std::unique_lock<std::mutex> lock(m_cardOpMtx);
  bool remove = false;
  auto curTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  for (auto it = m_id2Card.begin(); it != m_id2Card.end();) {
    auto timeStr = it->second.EndDate;
    // auto timeStamp = xbrother::util::String2Timestamp(timeStr);
    auto timeStamp = xbrother::util::Str2UnixTime(timeStr, "%d-%d-%d %d:%d:%d");
    if (curTime >= timeStamp) {
      auto reID = it->first.substr(0, it->first.find("-"));
      m_delCardFunc(reID, it->second.CardNumber);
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

  std::string filePath = m_filePath + "/smartdoor_card.json";
  std::ofstream outfile(filePath);
  outfile << std::setw(4) << js << std::endl;
  outfile.close();
  return true;
}

bool CTCCCardMgr::ParseFromFile(const std::string &cfgPath) {
  xbrother::util::MakePath(cfgPath);
  std::string strCfgPath = cfgPath + "/smartdoor_card.json";
  nlohmann::json jsCfg;
  std::ifstream file(strCfgPath);
  if (!file.is_open()) {
    Error("bnorth: {} file open error", strCfgPath);
    return false;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      Error("bnorth: {} parse error", strCfgPath);
      return false;
    }
    for (auto &cfg : jsCfg) {
      if (!cfg.contains("DoorNo") || !cfg.contains("CardNumber") || !cfg.contains("CardCode") ||
          !cfg.contains("StartDate") || !cfg.contains("EndDate") || !cfg.contains("OtherData")) {
        continue;
      }
      SCardAuth cardInfo;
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
    Error("bnorth: {} parse error", strCfgPath);
    return false;
  }
  return true;
}

void CTCCCardMgr::ExpiredCradCheck() {
  Info("ExpiredCradCheck thread run start.");
  while (m_runFlag) {
    if (RemoveExpiedCard()) Save2File();
    auto sleepTime = GetNearesExpiedTime();
    Info("bnorth:the next card will expire in {} seconds.", sleepTime);
    {
      std::unique_lock<std::mutex> lock(m_checkMtx);
      if (!m_runFlag) break;
      m_checkVar.wait_for(lock, std::chrono::seconds(sleepTime));
    }
  }
  Info("ExpiredCradCheck thread  exit.");
}

time_t CTCCCardMgr::GetNearesExpiedTime() {
  if (m_id2Card.empty()) return 60 * 60 * 1;  //空的时候返回一个小时
  std::time_t nearesExpiedTime = std::numeric_limits<std::time_t>::max();
  auto curTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  for (auto &[key, card] : m_id2Card) {
    // auto timeStamp = xbrother::util::String2Timestamp(card.EndDate);
    auto timeStamp = xbrother::util::Str2UnixTime(card.EndDate, "%d-%d-%d %d:%d:%d");
    nearesExpiedTime = std::min(nearesExpiedTime, timeStamp);
  }
  return nearesExpiedTime - curTime;
}

}  // namespace xboard
}  // namespace xbrother