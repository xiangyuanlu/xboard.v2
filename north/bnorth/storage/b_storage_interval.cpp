#include "b_storage_interval.h"

#include "b_file_csv.h"
#include "b_file_xml.h"
#include "pkg/util/system/systeam.h"
namespace xbrother {
namespace xboard {
BStorageByInterval::BStorageByInterval() {
  m_interval = 0.f;
}
BStorageByInterval::~BStorageByInterval() {}

int BStorageByInterval::Init() {
  m_file = std::make_shared<BFileCsv>();
  return SUCCESS_X;
}

int BStorageByInterval::Unmarshal(const std::string& rule) {
  float val = atof(rule.c_str());
  m_interval = val;
  return SUCCESS_X;
}

int BStorageByInterval::Storage(const SpotValue& spot) {
  auto curTime = std::chrono::system_clock::now();
  auto duration =
      std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastTime);
  if (duration.count() > m_interval) {
    // to do
    std::string strDate = m_path.substr(m_path.size() - std::string("YYYYMMDDHHmm.xxx").size());
    if (m_path.empty() || xbrother::util::IsNewDay(strDate)) {
      std::string path = "/xbrother/Measurement/";
      std::string fileName = xbrother::util::GetDateFileName();
      m_path = path + "PM_FSUID_" + fileName + ".csv";
      std::string tile = "序号\t设备id\t监控点ip\t系列号\t值类型\t值\t时间\t\t描述";
      m_file->Save(m_path, tile);
    }
    SPDataInfo data;
    data.time = xbrother::util::GetLocalTime();
    data.value = spot.value;
    m_file->Save(m_path, data);
    m_lastTime = std::chrono::system_clock::now();
  }

  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother