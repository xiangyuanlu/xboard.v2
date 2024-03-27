//管理点表的校验、读写
//对于所有点表操作，要求在一个线程里执行。不会有同时读写文件的场景
#pragma once
#include <OpenXLSX.hpp>
#include <nlohmann/json.hpp>
#include <set>
#include <unordered_map>
#include <vector>

#include "kuaiMqtt_def/kuaiMqtt_conf.h"
namespace xbrother {
namespace xboard {

//列号定义
//设备类型映射信息表
const int gj_device_type = 0;
const int gj_device_name = 1;
const int third_device_type = 2;
const int third_device_name = 3;

//设备测点信息表
const int gj_spot_id = 0;
const int gj_spot_name = 1;
const int third_spot_id = 2;
const int third_spot_name = 3;
const int spot_unit = 4;
const int alarm_display = 5;
const int resum_display = 6;
const int alarm_opreator = 7;
const int trigger_value = 8;
const int resum_value = 9;

//资源表文件，excel和json
class FileMgr {
 public:
  static bool Exist(const std::string &filePath);
  //校验点表
  static bool Valid(const std::string &oriFilePath, std::string &resMsg,
                    bool deepCheck = true);
  //获取资源表表头
  static void GetResourceHeader(std::vector<std::string> &headers);
  //生成完整的配置表
  static void SaveResource(
      const std::string &targetPath, const nlohmann::json &resJson);
  //校验更新配置表
  static void UpdateResource(const std::string &targetPath, const std::atomic<bool> &allowed, const nlohmann::json &resJson);

  //按点表更新配置表
  static void UpdateResource(const std::string &targetPath, const std::set<std::string> &deviceTypes, const nlohmann::json &resJson);
  //获取设备映射表信息
  static std::unordered_map<std::string, std::vector<std::string>> GetDeviceInfo(const std::string &targetPath);

  //获取测点映射关系<点表类型+测点序号，测点行内容>
  static std::unordered_map<std::string, std::vector<std::string>> getSpotInfo(const std::string &targetPath, const nlohmann::json &resJson);

  //默认映射表 did-oid（json,只记录设备
  static nlohmann::json
  GetDefaultMapper(const std::string &filePath);

  //*********小工具
  // string去除空白
  static void Trim(std::string &str);
};

class ExcelLabel {
 public:
  constexpr static const char *Sheet_Resource = "设备类型映射信息表";

  constexpr static const char *Label_gj_Device_ID = "共济设备类型";         // A
  constexpr static const char *Label_gj_Device_Name = "共济设备名称";       // B
  constexpr static const char *Label_Third_Device_ID = "第三方设备类型";    // C
  constexpr static const char *Label_Third_Device_Name = "第三方设备名称";  // D
  constexpr static const char *Label_gj_Spot_ID = "共济测点序号";           // A
  constexpr static const char *Label_gj_Spot_Name = "共济测点名称";         // B
  constexpr static const char *Label_Third_Spot_ID = "第三方测点序号";      // C
  constexpr static const char *Label_Third_Spot_Name = "第三方测点名称";    // D
  constexpr static const char *Label_Unit = "单位";                         // E
  constexpr static const char *Label_Alarm_Display = "告警显示";            // E
  constexpr static const char *Label_Resum_Display = "正常显示";            // G
  constexpr static const char *Label_Operator = "运算符";                   // H
  constexpr static const char *Label_Trigger_Value = "触发告警值";          // I
  constexpr static const char *Label_Resum_Value = "恢复告警值";            // J
};

}  // namespace xboard
}  // namespace xbrother
