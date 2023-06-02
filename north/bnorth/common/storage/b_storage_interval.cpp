#include "b_storage_interval.h"

#include <unistd.h>

#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BStorageByInterval::BStorageByInterval() {}
BStorageByInterval::~BStorageByInterval() {}

int BStorageByInterval::Init(const std::string& type) {
  // if (type == "scv" || type == "txt")
  //   m_file = std::make_shared<BFileCsv>();
  // else if (type == "xml")
  //   m_file = std::make_shared<BFileXml>();

  // m_file->Init("");

  //计算启动后的第一个计时器时间
  m_nextSaveTime = GetNextTime(m_rule.intervalVal);
  m_curStart = m_nextSaveTime - m_rule.intervalVal * 60;
  m_curEnd = m_nextSaveTime;

  return SUCCESS_X;
}

//获取下一次的时间，分钟为单位
time_t BStorageByInterval::GetNextTime(int interval) {
  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  auto timeInfo = localtime(&nowTimeT);

  auto mintutes = timeInfo->tm_hour * 60 + timeInfo->tm_min;
  auto nextMintute = mintutes - mintutes % interval + interval;

  auto nextTime = nowTimeT + (nextMintute - mintutes) * 60;
  return nextTime;
}

int BStorageByInterval::Storage(const SpotValue& spot) {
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

void BStorageByInterval::Save2File() {
  TelcomHistoryData data;
  data.SUID = m_rule.SUID;
  data.SPID = m_rule.SPID;
  data.spNiceName = m_rule.SPName;
  data.deviceId = m_rule.deviceId;
  data.deviceName = m_rule.deviceName;
  data.resourceId = m_lastValue.resource_id;
  data.maxVal = m_maxValue.value;
  data.maxTime = Time2String(time_t(m_maxValue.time_ms));
  data.minVal = m_minValue.value;
  data.minTime = Time2String(time_t(m_minValue.time_ms));
  data.periodEnd = Time2String(time_t(m_curStart));
  data.periodEnd = Time2String(time_t(m_curEnd));
  // m_file->SaveHistory("", data);
}

std::string BStorageByInterval::Time2String(time_t time) {
  struct tm* tmp;
  char charTime[64];
  tmp = localtime(&time);
  strftime(charTime, 64, "%Y-%m-%d %H:%M:%S", tmp);
  return std::string(charTime);
}

}  // namespace xboard
}  // namespace xbrother