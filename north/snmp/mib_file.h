//管理自定义点表的校验
// TODO将点表解析转移到该模块
#pragma once
#include <string>

#include "snmpdef/mib_define.h"

namespace xbrother {
namespace xboard {

class MibFile {
 public:
  //校验点表
  static bool Valid(const std::string &filePath);
  //获取资源表表头
  static void GetResourceHeader(std::vector<std::string> &headers);
};

class TableLabel {
 public:
  constexpr static const char *Label_Device_Name = "设备名";        // A
  constexpr static const char *Label_Device_ID = "设备编号";        // B
  constexpr static const char *Label_Spot_Name = "信号点名称";      // C
  constexpr static const char *Label_Spot_OID = "信号点OID";        // D
  constexpr static const char *Label_Value_Type = "值类型";         // E
  constexpr static const char *Label_Spot_ID = "测点ID";            // F
  constexpr static const char *Label_Access = "读写权限";           // G
  constexpr static const char *Label_Unit = "单位";                 // H
  constexpr static const char *Label_Value_Enum = "值列举";         // I
  constexpr static const char *Label_Device_Type = "设备类型";      // J
  constexpr static const char *Label_Transfer_Params = "通信参数";  // K
};

}  // namespace xboard
}  // namespace xbrother
