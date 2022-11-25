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

//点表文件
class MibFile {
 public:
  static bool Exist(const std::string &filePath);
  //校验点表
  static int Valid(const std::string &filePath, bool deepCheck = true);
  //获取资源表表头
  static void GetResourceHeader(std::vector<std::string> &headers);
  //获取静态配置表表头
  static void GetStaticHeader(std::vector<std::string> &headers);
  //*********小工具
  static std::string GetCodeMsg(int fileCode);
  // string去除首位空白
  static std::string Trim(const std::string &str);

 public:
  MibFile();
  ~MibFile();
  //生成完整的资源表
  void SaveResource(const std::string &path, const std::string &flag,
                    const nlohmann::json &resJson, const nlohmann::json &mapper,
                    const std::pair<std::string, std::string> &systemResource);
  //解析成rid(did+sid)-oid的映射表
  bool BuildMapper(const std::string &filePath,
                   std::unordered_map<std::pair<std::string, std::string>,
                                      std::string, hash_pair> &mapper);
  void WaitSaving();
  inline bool IsSaving() { return m_saving; }

 private:
  //获取一个带有表头的空表
  void GetEmptyExcel(OpenXLSX::XLDocument &doc, const std::string &path);

 private:
  std::atomic<bool> m_saving;              //正在写表
  std::mutex m_mtxSaved;                   //写表完成互斥量
  std::condition_variable m_tableUpdated;  // 写表完成条件变量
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
