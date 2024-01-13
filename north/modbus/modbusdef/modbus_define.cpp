#include "snmp_define.h"

/*** OidNode ***/
namespace xbrother {
namespace xboard {

RegValue::RegValue() : resourceID("-1"), value("-99999"), valueAccess(ValueAccess::VRead), isInteger(false) {}

RegValue::RegValue(std::string _value)
    : resourceID("-1"), value(_value), valueAccess(ValueAccess::VRead), isInteger(false) {}

//对于设备，value保持为设备名status保持为normal
//对于测点，只写测点value保持为defaultValue
//错误的值类型，一律视为DisplayString
RegValue::RegValue(std::string _resourceID, std::string _access, std::variant<int, std::string> _value, bool _integer)
    : resourceID(_resourceID), value(_value), isInteger(_integer) {
  //_access直接来源于cmdb
  if (_access == "r") {
    valueAccess = ValueAccess::VRead;
  } else if (_access == "w") {
    valueAccess = ValueAccess::VWrite;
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