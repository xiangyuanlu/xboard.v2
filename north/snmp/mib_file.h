//管理点表的校验、读写
//对于所有点表操作，要求在一个线程里执行。不会有同时读写文件的场景
#pragma once
#include <OpenXLSX.hpp>
#include <atomic>
#include <nlohmann/json.hpp>
#include <unordered_map>

#include "msg_manager.h"
#include "snmpdef/mib_define.h"

namespace xbrother {
namespace xboard {

//文件错误类型
enum FileCode : int {
  Valid = 0,            //合法的
  Not_Exist = -1,       //不存在
  Not_File = -2,        //不是合法文件，编码或文件解码错误
  Invalid_Sheet = -3,   //无效工作表
  Invalid_Header = -4,  //无效表头
  //********具体行错误，返回大于0的行号
};

typedef std::unordered_map<std::pair<std::string, std::string>, std::string,
                           hash_pair>
    delegateRID2OIDMap;

//资源表文件，excel和json
class MibFile {
 public:
  static bool Exist(const std::string &filePath);
  //校验点表
  static int Valid(const std::string &oriFilePath, bool deepCheck = true);
  //获取资源表表头
  static void GetResourceHeader(std::vector<std::string> &headers);
  //获取静态配置表表头
  static void GetStaticHeader(std::vector<std::string> &headers);
  //获取一个带有表头的空表
  static void GetEmptyExcel(OpenXLSX::XLDocument &doc, const std::string &path);
  //生成完整的资源表
  static void SaveResource(
      const std::string &targetPath, const std::string &mapperPath,
      const std::string &flag, const nlohmann::json &resJson,
      const std::pair<std::string, std::string> &systemResource);
  //解析成rid(did+sid)-oid的映射表
  static delegateRID2OIDMap GetDIYMapper(const std::string &filePath);

  //默认映射表 did-oid（json,只记录设备
  static nlohmann::json GetDefaultMapper(const std::string &filePath);
  //保存默认映射表
  static void SaveMapper(const std::string &filePath,
                         const nlohmann::json &mapper);

  //*********小工具
  static std::string GetCodeMsg(int fileCode);
  // string去除首位空白
  static std::string Trim(const std::string &str);

  // TODO合并系统工具
  //获取系统内存大小和可用内存，依据free指令 单位为kb
  static bool GetSysMemStatus(uint32_t &totalMem, uint32_t &usedMem);
};

class ExcelLabel {
 public:
  constexpr static const char *Sheet_Resource = "OID与测点ID表";
  constexpr static const char *Sheet_Static = "静态配置点表";
  constexpr static const char *Label_Device_Name = "设备名称(只读)";      // A
  constexpr static const char *Label_Device_ID = "设备编码(只读)";        // B
  constexpr static const char *Label_Spot_Name = "信号点名称(只读)";      // C B
  constexpr static const char *Label_Spot_OID = "信号点OID";              // D C
  constexpr static const char *Label_Spot_OID_Read = "信号点OID(只读)";   // D C
  constexpr static const char *Label_Value_Type = "值类型(只读)";         // E D
  constexpr static const char *Label_Spot_ID = "测点ID(只读)";            // F E
  constexpr static const char *Label_Access = "读写权限(只读)";           // G G
  constexpr static const char *Label_Unit = "单位(只读)";                 // H
  constexpr static const char *Label_Value_Enum = "值列举(只读)";         // I
  constexpr static const char *Label_Device_Type = "设备类型(只读)";      // J
  constexpr static const char *Label_Transfer_Params = "通信参数(只读)";  // K
  constexpr static const char *Label_Static_Value = "固定点值(只读)";     // F
  constexpr static const char *Label_Description = "描述(只读)";          //   K
};

}  // namespace xboard
}  // namespace xbrother
