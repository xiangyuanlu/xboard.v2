#include "ctcc_storage_interval.h"

#include <unistd.h>

#include <vector>

#include "../ctcc_file/ctcc_file_xml.h"
#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
CTCCStorageByInterval::CTCCStorageByInterval() {}
CTCCStorageByInterval::~CTCCStorageByInterval() {}

int CTCCStorageByInterval::Init(const std::string& type) {
  //计算启动后的第一个计时器时间
  m_curStart = GetCurTime();
  m_curEnd = m_curStart + (int)m_rule.intervalVal * 60;
  m_nextSaveTime = m_curEnd;

  return SUCCESS_X;
}

//获取下一次的时间，分钟为单位
time_t CTCCStorageByInterval::GetNextTime(int interval) { return time(0) + interval * 60; }

time_t CTCCStorageByInterval::GetCurTime() {
  auto now = std::chrono::system_clock::now();
  auto nowTimeT = std::chrono::system_clock::to_time_t(now);
  return nowTimeT;
}
time_t CTCCStorageByInterval::GetStartTime() { return time(0); }

time_t CTCCStorageByInterval::GetEndTime(int interval) { return time(0) + interval * 60; }

int CTCCStorageByInterval::Storage(const SpotValue& spot) {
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

void CTCCStorageByInterval::Save2File() {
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
  CTCCFileXml::GetInstance().SaveHistory(m_path, data);

  // SendDevicesDataInfo sendInfo;
  // sendInfo.SUID = m_rule.SUID;
  // DeviceTSemaphores deviceInfo;
  // deviceInfo.ID = data.deviceId;
  // TSemaphore spotInfo;
  // spotInfo.SPID = m_rule.SPID;
  // spotInfo.Type = EnumType(atoi(m_rule.SPType.c_str()));
  // spotInfo.Status = m_rule.deviceInfo.TSemaphores.push_back(spotInfo);
  // sendInfo.Values.devices.push_back(deviceInfo);

  // std::vector<std::pair<std::string, std::vector<std::string>>> vecDivices;
  // std::pair<std::string, std::vector<std::string>> device;
  // std::vector<std::string> vecSpids;
  // device = std::make_pair(data.deviceId, vecSpids);
  // vecDivices.push_back(device);
  // auto clientMgr = CTCCCenter::GetInstance().Context()->clientMgr;
  // for (auto client : clientMgr->GetAllClients()) {
  //   client.second->SendDevicesData(vecDivices);
  // }
}

std::string CTCCStorageByInterval::Time2String(time_t time) {
  struct tm* tmp;
  char charTime[64];
  tmp = localtime(&time);
  strftime(charTime, 64, "%Y-%m-%d %H:%M:%S", tmp);
  return std::string(charTime);
}

int CTCCStorageByInterval::Check() {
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