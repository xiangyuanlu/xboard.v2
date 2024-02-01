#include "snmp_define.h"

/*** OidNode ***/
namespace xbrother {
namespace xboard {

RegValue::RegValue() {
  resourceID = "-1";
  value = 0;
  funcCode = 4;
  valueAccess = ValueAccess::VRead;
  isInteger = false;
}

RegValue::RegValue(uint16_t val) {
  resourceID = "-1";
  value = val;
  funcCode = 4;
  valueAccess = ValueAccess::VRead;
  isInteger = false;
}

//对于设备，value保持为设备名status保持为normal
//对于测点，只写测点value保持为defaultValue
//错误的值类型，一律视为DisplayString
RegValue::RegValue(std::string resourceid, std::string access, uint8_t code,
                   uint16_t val, bool integer)
    : resourceID(resourceid), value(val), isInteger(integer), funcCode(code) {
  //_access直接来源于cmdb
  if (access == "r") {
    valueAccess = ValueAccess::VRead;
  } else if (access == "w") {
    89 valueAccess = ValueAccess::VWrite;
  } else {
    valueAccess = ValueAccess::VReadWrite;
  }
}

void StaticValueMap::SetValue(std::map<std::string, StaticRegValue>&& valueMap) {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_valueMap = valueMap;
}

void StaticValueMap::SetValue(const std::string& sKey, const std::string& sValue) {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_valueMap[sKey].value = sValue;
}

void StaticValueMap::SetValue(const std::string& sKey, const StaticRegValue& sValue) {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_valueMap[sKey] = sValue;
}

const std::map<std::string, StaticRegValue>& StaticValueMap::Content() {
  std::lock_guard<std::mutex> locker(m_mtx);
  return m_valueMap;
}

void StaticValueMap::Clear() {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_valueMap.clear();
}

}  // namespace xboard
}  // namespace xbrother