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
  // if (type == "scv" || type == "txt")
  //   m_file = std::make_shared<BFileCsv>();
  // else if (type == "xml")
  //   m_file = std::make_shared<CTCFileXml>();
  // auto strTmpDate = xbrother::util::GetDateFileName();
  // m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  // m_path = "/home/xbrother/tmpData/Spot/" + m_date;
  // m_file->Init(m_path, m_rule.SUID);

  //计算启动后的第一个计时器时间
  // m_nextSaveTime = GetNextTime(m_rule.intervalVal);
  // m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
  // m_curEnd = m_nextSaveTime;
  m_curStart = GetCurTime();
  m_curEnd = m_curStart + (int)m_rule.intervalVal * 60;
  m_nextSaveTime = m_curEnd;

  return SUCCESS_X;
}

//获取下一次的时间，分钟为单位
time_t CTCStorageByInterval::GetNextTime(int interval) {
  /*auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  auto timeInfo = localtime(&nowTimeT);

  auto mintutes = timeInfo->tm_hour * 60 + timeInfo->tm_min;
  auto nextMintute = mintutes - mintutes % interval + interval;

  auto nextTime = nowTimeT + (nextMintute - mintutes) * 60;
  return nextTime;*/
  return time(0) + interval * 60;
}

time_t CTCStorageByInterval::GetCurTime() {
  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  return nowTimeT;
}
time_t CTCStorageByInterval::GetStartTime() { return time(0); }

time_t CTCStorageByInterval::GetEndTime(int interval) { return time(0) + interval * 60; }

int CTCStorageByInterval::Storage(const SpotValue& spot) {
  if (m_minValue.value.empty() || m_maxValue.value.empty()) {
    m_minValue = m_maxValue = spot;
    m_minTime = m_maxTime = GetCurTime();

  } else {
    float minValue = atof(m_minValue.value.c_str());
    float maxValue = atof(m_maxValue.value.c_str());
    float curValue = atof(spot.value.c_str());
    if (minValue > curValue) {
      m_minValue = spot;
      m_minTime = GetCurTime();
    }
    if (maxValue < curValue) {
      m_maxValue = spot;
      m_maxTime = GetCurTime();
    }
  }
  m_lastValue = spot;
  return SUCCESS_X;
}

void CTCStorageByInterval::Save2File() {
  if (m_minValue.value.empty() || m_maxValue.value.empty()) return;
  TelcomHistoryData data;
  data.SUID = m_rule.SUID;
  data.SPID = m_rule.SPID;
  data.spNiceName = m_rule.SPName;
  data.deviceId = m_rule.deviceId;
  data.deviceName = m_rule.deviceName;
  data.resourceId = m_lastValue.resource_id;
  data.maxVal = m_maxValue.value;
  data.maxTime = Time2String(time_t(m_maxValue.timestamp));
  data.minVal = m_minValue.value;
  data.minTime = Time2String(time_t(m_minValue.timestamp));
  data.periodStart = Time2String(time_t(m_curStart));
  data.periodEnd = Time2String(time_t(m_curEnd));
  // m_file->SaveHistory(m_path, data);
  CTCFileXml::GetInstance().SaveHistory(m_path, data);
}

std::string CTCStorageByInterval::Time2String(time_t time) {
  struct tm* tmp;
  char charTime[64];
  tmp = localtime(&time);
  strftime(charTime, 64, "%Y-%m-%d %H:%M:%S", tmp);
  return std::string(charTime);
}

int CTCStorageByInterval::Check() {
  // if (xbrother::util::IsNewDay(m_date)) {
  //   auto strTmpDate = xbrother::util::GetDateFileName();
  //   m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  //   m_path = "/home/xbrother/tmpData/Spot/" + m_date;
  //   //m_file->Reset(m_path);
  // }

  auto nowTimeT = GetCurTime();
  if (nowTimeT >= m_nextSaveTime) {
    Save2File();
    // m_nextSaveTime = GetNextTime(m_rule.intervalVal);
    // m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
    // m_curEnd = m_nextSaveTime;
    m_curStart = GetCurTime();
    m_curEnd = m_curStart + (int)m_rule.intervalVal * 60;
    m_nextSaveTime = m_curEnd;
    m_minValue = m_maxValue = {};
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother