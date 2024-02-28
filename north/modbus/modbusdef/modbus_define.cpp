#include "modbus_define.h"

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
RegValue::RegValue(const std::string& resourceid, const std::string& access,
                   uint8_t code, uint16_t val, bool integer)
    : resourceID(resourceid), value(val), isInteger(integer), funcCode(code) {
  //_access直接来源于cmdb
  if (access == "r") {
    valueAccess = ValueAccess::VRead;
  } else if (access == "w") {
    valueAccess = ValueAccess::VWrite;
  } else {
    valueAccess = ValueAccess::VReadWrite;
  }
}

}  // namespace xboard
}  // namespace xbrother