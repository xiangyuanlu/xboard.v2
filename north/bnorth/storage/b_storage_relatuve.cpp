#include "b_storage_relatuve.h"

#include "b_file_csv.h"
#include "b_file_xml.h"
#include "pkg/util/system/systeam.h"
namespace xbrother {
namespace xboard {
BStorageByRelatuve::BStorageByRelatuve() {
  m_relatuveVal = 0.f;
}
BStorageByRelatuve::~BStorageByRelatuve() {}

int BStorageByRelatuve::Init() {
  m_file = std::make_shared<BFileCsv>();
  return SUCCESS_X;
}

int BStorageByRelatuve::Unmarshal(const std::string& rule) {
  float val = atof(rule.c_str());
  m_relatuveVal = val;
  return SUCCESS_X;
}

int BStorageByRelatuve::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) / curVal) > m_relatuveVal) {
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
  }
  m_lastValue = spot;
  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother