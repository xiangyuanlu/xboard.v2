//管理点表的校验、读写
//对于所有点表操作，要求在一个线程里执行。不会有同时读写文件的场景
#pragma once
#include <OpenXLSX.hpp>
#include <nlohmann/json.hpp>

#include "snmpdef/snmp_define.h"

namespace xbrother {
namespace xboard {

//资源表文件，excel和json
class MibFile {
 public:
  static bool Exist(const std::string &filePath);
  //校验点表
  static bool Valid(const std::string &oriFilePath, std::string &resMsg,
                    bool deepCheck = true);
  //获取资源表表头
  static void GetResourceHeader(std::vector<std::string> &headers);
  //获取静态配置表表头
  static void GetStaticHeader(std::vector<std::string> &headers);
  //获取一个带有表头的空表
  static void GetEmptyExcel(OpenXLSX::XLDocument &doc, const std::string &path);
  //生成完整的资源表
  static void SaveResource(
      const std::string &targetPath, const std::string &mapperPath,
      const std::atomic<bool> &allowed, const nlohmann::json &resJson,
      const std::shared_ptr<StaticValueMap> &systemResource);
  //解析成rid(did+sid)-oid的映射表
  static DelegateRID2OIDMap GetDIYMapper(const std::string &filePath);

  //默认映射表 did-oid（json,只记录设备
  static nlohmann::json GetDefaultMapper(const std::string &filePath);
  //保存默认映射表
  static void SaveMapper(const std::string &filePath,
                         const nlohmann::json &mapper);

  //*********小工具
  // string去除首位空白
  static std::string Trim(const std::string &str);
};

class ExcelLabel {
 public:
  constexpr static const char *Sheet_Resource = "OID与测点ID表";
  constexpr static const char *Sheet_Static = "静态配置点表";

  constexpr static const char *Label_Device_Name_Read = "设备名称(只读)";  // A
  constexpr static const char *Label_Device_ID_Read = "设备编码(只读)";    // B
  constexpr static const char *Label_Spot_Name_Read = "信号点名称(只读)";  // C
  constexpr static const char *Label_Spot_Name = "信号点名称";             // _B
  constexpr static const char *Label_Spot_OID = "信号点OID";            // D C
  constexpr static const char *Label_Value_Type_Read = "值类型(只读)";  // E D
  constexpr static const char *Label_Spot_ID_Read = "测点ID(只读)";     // F E
  constexpr static const char *Label_Access_Read = "读写权限(只读)";    // G G
  constexpr static const char *Label_Unit_Read = "单位(只读)";          // H
  constexpr static const char *Label_Value_Enum_Read = "值列举(只读)";  // I
  constexpr static const char *Label_Device_Type_Read = "设备类型(只读)";  // J
  constexpr static const char *Label_Transfer_Params_Read =
      "通信参数(只读)";                                                // K
  constexpr static const char *Label_Static_Value = "固定点值";        // _F
  constexpr static const char *Label_Description_Read = "描述(只读)";  // _K
};

}  // namespace xboard
}  // namespace xbrother
