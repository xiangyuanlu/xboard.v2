#include "ctc_storage_interval.h"

#include <unistd.h>

#include "file/CTC/ctc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCStorageByInterval::CTCStorageByInterval() {}
CTCStorageByInterval::~CTCStorageByInterval() {}

int CTCStorageByInterval::Init(const std::string& type) {
  if (type == "scv" || type == "txt")
    m_file = std::make_shared<BFileCsv>();
  else if (type == "xml")
    m_file = std::make_shared<CTCFileXml>();

  //计算启动后的第一个计时器时间
  m_nextSaveTime = GetNextTime(m_rule.intervalVal);
  m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
  m_curEnd = m_nextSaveTime;

  // std::thread timer_tm(&CTCStorageByInterval::TimerLoop, this);
  // pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
  // m_timerThread.swap(timer_tm);

  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd"));
  m_path = "/home/xbrother/tmpHistory/" + m_date;

  m_file->Init(m_path);

  return SUCCESS_X;
}
// int CTCStorageByInterval::TimerLoop() {
//   while (m_started) {
//     // m_timerMgr->DetectTimerList();
//     auto now = std::chrono::system_clock::now();
//     auto nowTimeT = std::chrono::system_clock::to_time_t(now);
//     if (nowTimeT >= m_nextSaveTime) {
//       // Storage();
//       m_nextSaveTime = GetNextTime(m_rule.intervalVal);
//       Save2File();
//       m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
//       m_curEnd = m_nextSaveTime;
//     }
//     usleep(1000);
//   }
//   return SUCCESS_X;
// }

int CTCStorageByInterval::Unmarshal(const std::string& rule) {
  StorageDataConvert::Json2Storage(rule, m_rule);
  return SUCCESS_X;
}

//获取下一次的时间，分钟为单位
time_t CTCStorageByInterval::GetNextTime(int interval) {
  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  auto timeInfo = localtime(&nowTimeT);

  auto mintutes = timeInfo->tm_hour * 60 + timeInfo->tm_min;
  auto nextMintute = mintutes - mintutes % interval + interval;

  auto nextTime = nowTimeT + (nextMintute - mintutes) * 60;
  return nextTime;
}

int CTCStorageByInterval::Storage(const SpotValue& spot) {
  float lastVel = atof(m_lastValue.value.c_str());
  float curVel = atof(spot.value.c_str());
  if (m_minValue.value.empty() || m_maxValue.value.empty()) {
    m_minValue = m_maxValue = spot;
  } else {
    if (lastVel > curVel) {
      m_minValue = spot;
      m_maxValue = m_lastValue;
    } else {
      m_minValue = m_lastValue;
      m_maxValue = spot;
    }
  }
  m_lastValue = spot;
  return SUCCESS_X;
}

void CTCStorageByInterval::Save2File() {
  TelcomHistoryData data;
  data.spid = m_lastValue.resource_id;
  data.maxVal = m_maxValue.value;
  data.maxTime = Time2String(time_t(m_maxValue.time_ms));
  data.minVal = m_minValue.value;
  data.minTime = Time2String(time_t(m_minValue.time_ms));
  data.periodEnd = Time2String(time_t(m_curStart));
  data.periodEnd = Time2String(time_t(m_curEnd));
  m_file->SaveHistory(m_path, data);
}

std::string CTCStorageByInterval::Time2String(time_t time) {
  struct tm* tmp;
  char charTime[64];
  tmp = localtime(&time);
  strftime(charTime, 64, "%Y-%m-%d %H:%M:%S", tmp);
  return std::string(charTime);
}

int CTCStorageByInterval::Check() {
  if (xbrother::util::IsNewDay(m_date)) {
    auto strTmpDate = xbrother::util::GetDateFileName();
    m_date = strTmpDate.substr(0, sizeof("yyyymmdd"));
    m_path = "/home/xbrother/tmpHistory/" + m_date;
    m_file->Rset();
  }

  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  if (nowTimeT >= m_nextSaveTime) {
    m_nextSaveTime = GetNextTime(m_rule.intervalVal);
    Save2File();
    m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
    m_curEnd = m_nextSaveTime;
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother