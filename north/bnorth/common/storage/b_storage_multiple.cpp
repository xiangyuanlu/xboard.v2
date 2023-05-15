#include "b_storage_multiple.h"

#include <nlohmann/json.hpp>

#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BStorageByMultiple::BStorageByMultiple() {}
BStorageByMultiple::~BStorageByMultiple() {}

int BStorageByMultiple::Init(const std::string& type) {
  if (type == "scv" || type == "txt")
    m_file = std::make_shared<BFileCsv>();
  else if (type == "xml")
    m_file = std::make_shared<BFileXml>();
  m_file->Init("");
  return SUCCESS_X;
}

int BStorageByMultiple::Unmarshal(const std::string& rule) {
  StorageDataConvert::Json2Storage(rule, m_rule);
  return SUCCESS_X;
}

int BStorageByMultiple::Storage(const SpotValue& spot) {
  float curVal = std::atof(spot.value.c_str());
  float lastVal = std::atof(m_lastValue.value.c_str());
  if ((abs(curVal - lastVal) > m_rule.intervalVal) || (abs(curVal - lastVal) / curVal) > m_rule.percentVal) {
    BaseData data;
    data.spid = spot.resource_id;
    data.deviceID = spot.resource_id;
    data.deviceName = spot.resource_id;
    m_file->SaveHis("", data);
  }
  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother