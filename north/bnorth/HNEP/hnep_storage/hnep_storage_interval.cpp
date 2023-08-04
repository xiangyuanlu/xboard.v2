#include "hnep_storage_interval.h"

#include <unistd.h>

#include "../hnep_file/hnep_file_csv.h"
#include "hnep_storage_data_convert.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
HNEPStorageByInterval::HNEPStorageByInterval() {}
HNEPStorageByInterval::~HNEPStorageByInterval() {}

int HNEPStorageByInterval::Init(const std::string& type) {
  //计算启动后的第一个计时器时间
  m_curStart = GetCurTime();
  m_curEnd = m_curStart + (int)m_rule.intervalVal * 60;
  m_nextSaveTime = m_curEnd;

  return SUCCESS_X;
}

//获取下一次的时间，分钟为单位
time_t HNEPStorageByInterval::GetNextTime(int interval) { return time(0) + interval * 60; }

time_t HNEPStorageByInterval::GetCurTime() {
  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  return nowTimeT;
}
time_t HNEPStorageByInterval::GetStartTime() { return time(0); }

time_t HNEPStorageByInterval::GetEndTime(int interval) { return time(0) + interval * 60; }

int HNEPStorageByInterval::Storage(const SpotValue& spot) {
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

void HNEPStorageByInterval::Save2File() {
  if (m_minValue.value.empty() || m_maxValue.value.empty()) return;
  HEEPHistoryData data;
  HNEPStorageDataConvert::RuleInfo2FileInfo(m_rule, m_lastValue.value, data);
  HNEPFileCsv::GetInstance().SaveHistory("", data);
}

std::string HNEPStorageByInterval::Time2String(time_t time) {
  struct tm* tmp;
  char charTime[64];
  tmp = localtime(&time);
  strftime(charTime, 64, "%Y-%m-%d %H:%M:%S", tmp);
  return std::string(charTime);
}

int HNEPStorageByInterval::Check() {
  auto nowTimeT = GetCurTime();
  if (nowTimeT >= m_nextSaveTime) {
    Save2File();
    m_curStart = GetCurTime();
    m_curEnd = m_curStart + (int)m_rule.intervalVal * 60;
    m_nextSaveTime = m_curEnd;
    m_minValue = m_maxValue = {};
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother