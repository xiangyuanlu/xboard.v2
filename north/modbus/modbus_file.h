//管理点表的校验、读写
//对于所有点表操作，要求在一个线程里执行。不会有同时读写文件的场景
#pragma once
#include <OpenXLSX.hpp>
#include <algorithm>
#include <exception>
#include <nlohmann/json.hpp>

#include "modbusdef/modbus_define.h"

namespace xbrother {
namespace xboard {

class MdbsRegManager {
 public:
  static MdbsRegManager *GetMdbsRegManager() {
    static MdbsRegManager instance;
    return &instance;
  }

  std::string RemoveNonDigits(const std::string &input) {
    std::string result;
    std::copy_if(
        input.begin(), input.end(), std::back_inserter(result),
        [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });

    return result;
  }

  uint16_t GetRegNum(const std::string &id) {
    // 将id转为数字
    uint16_t val;
    try {
      val = std::stoul(RemoveNonDigits(id)) % 0xffff;
    } catch (...) {
      throw std::invalid_argument("id is error");
    }
    return val;
  }

 private:
  MdbsRegManager() {}
};

//资源表文件，excel和json
class ModbusFile {
 public:
  static bool Exist(const std::string &filePath);
  //校验点表
  static bool Valid(const std::string &oriFilePath, std::string &resMsg,
                    bool deepCheck = true);
  //获取资源表表头
  static std::vector<std::string> &GetResourceHeader();

  //生成完整的资源表
  static void SaveResource(const std::string &targetPath,
                           const std::string &mapperPath, bool allowed,
                           const nlohmann::json &resJson, bool isDiy = false);
  //解析成rid(did+sid)-reg的映射表
  static RidToReg GetDIYMapperByExcel(const std::string &filePath);

  static nlohmann::json GetDIYMapper(const std::string &filePath);

  //默认映射表 did-reg（json,只记录设备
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
  constexpr static const char *Sheet_Resource = "寄存器与测点ID表";
  constexpr static const char *Label_Device_Name_Read = "设备名称(只读)";  // A
  constexpr static const char *Label_Device_ID_Read = "设备编码(只读)";    // B
  constexpr static const char *Label_Spot_Name_Read = "信号点名称(只读)";  // C
  constexpr static const char *Label_Spot_Name = "信号点名称";             // _B
  constexpr static const char *Label_Spot_FUNCODE = "功能码";  // D C
  constexpr static const char *Label_Spot_REG = "寄存器号";
  constexpr static const char *Label_Spot_REG_ALIA = "寄存器别名";
  constexpr static const char *Label_Value_Type_Read = "值类型(只读)";  // E D
  constexpr static const char *Label_Spot_ID_Read = "测点序号(只读)";   // F E
  constexpr static const char *Label_Access_Read = "读写权限(只读)";    // G G
  constexpr static const char *Label_Unit_Read = "单位(只读)";          // H
  constexpr static const char *Label_Value_Enum_Read = "值列举(只读)";  // I
  constexpr static const char *Label_Device_Type_Read = "设备类型(只读)";  // J
  constexpr static const char *Label_Transfer_Params_Read =
      "通信参数(只读)";                                                // K
  constexpr static const char *Label_Static_Value = "固定点值";        // _F
  constexpr static const char *Label_Description_Read = "描述(只读)";  // _K

  enum ColNum {
    DeviceName,
    DeviceID,
    SpotName,
    SpotFunCode,
    SpotRegAddr,
    SpotRegAlia,
    ValueType,
    SpotID,
    Access,
    Unit,
    ValueEnum,
    DeviceType,
    Transfer,
    StaticValue,
    Descript
  };
};

}  // namespace xboard
}  // namespace xbrother
