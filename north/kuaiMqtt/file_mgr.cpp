#include "file_mgr.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <unistd.h>

#include <regex>

#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/util/log/log.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/strings/x_replace.h"
#include "xlsxwriter.h"

namespace xbrother {
namespace xboard {

using namespace util;
using internal::pkg::proto::common::ProgressMsg;

bool FileMgr::Exist(const std::string& filePath) { return access(filePath.c_str(), F_OK) == 0; }

// TODO:校验后去除前后空格、校验静态点表
bool FileMgr::Valid(const std::string& oriFilePath, std::string& resMsg, bool deepCheck) {
  return false;
}

void FileMgr::GetResourceHeader(std::vector<std::string>& headers) {
  headers = {
      ExcelLabel::Sheet_Resource, ExcelLabel::Label_gj_Device_ID, ExcelLabel::Label_gj_Device_Name,
      ExcelLabel::Label_Third_Device_ID, ExcelLabel::Label_Third_Device_Name, ExcelLabel::Label_gj_Spot_ID,
      ExcelLabel::Label_gj_Spot_Name, ExcelLabel::Label_Third_Spot_ID, ExcelLabel::Label_Third_Spot_Name,
      ExcelLabel::Label_Unit, ExcelLabel::Label_Alarm_Display, ExcelLabel::Label_Resum_Display,
      ExcelLabel::Label_Operator, ExcelLabel::Label_Trigger_Value, ExcelLabel::Label_Resum_Value};
}

//保存资源表(第一次生成)
void FileMgr::SaveResource(const std::string& targetPath, const nlohmann::json& resJson) {
  lxw_workbook* workbook = workbook_new(targetPath.c_str());
  lxw_worksheet* worksheet = workbook_add_worksheet(workbook, ExcelLabel::Sheet_Resource);
  int rowIndex = 0;
  // 0          1           3            4
  // A          B           D            E
  //共济设备类型  共济设备名称  第三方设备类型 第三方设备名称
  //创建资源表表头
  worksheet_write_string(worksheet, rowIndex, 0, ExcelLabel::Label_gj_Device_ID, NULL);
  worksheet_write_string(worksheet, rowIndex, 1, ExcelLabel::Label_gj_Device_Name, NULL);
  worksheet_write_string(worksheet, rowIndex, 2, ExcelLabel::Label_Third_Device_ID, NULL);
  worksheet_write_string(worksheet, rowIndex, 3, ExcelLabel::Label_Third_Device_Name, NULL);

  //进度1/4-1/2
  //为满足导出默认点表时总是导出全量资源，映射表中可能尚未记录新增设备信息
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    rowIndex++;
    //如果有该设备类型,至少有一组测点和一个设备
    const nlohmann::json& resourceGroup = resJson[i];
    const nlohmann::json& devicesArray = resourceGroup["devices"];
    const nlohmann::json& spotsArray = resourceGroup["spots"];
    std::string deviceName = "";
    // cmdb中点表至少添加一个设备
    if (devicesArray.size() > 0) {
      const nlohmann::json& deviceBaseInfo = devicesArray[0];
      deviceName = deviceBaseInfo["attributes"]["name"];
    }

    std::string deviceType = resourceGroup["device_type"];

    //写入设备类型和名称
    worksheet_write_string(worksheet, rowIndex, 0, deviceType.c_str(), NULL);
    worksheet_write_string(worksheet, rowIndex, 1, deviceName.c_str(), NULL);

    //为该类型设备创建sheet
    int deviceRowIndex = 0;
    lxw_worksheet* deviceWorksheet = workbook_add_worksheet(workbook, deviceType.c_str());
    // 0          1           2            3             4   5      6       7     8       9
    // A          B           C            D             E   F      G       H     I       J
    //共济测点序号  共济测点名称  第三方测点序号 第三方测点名称 单位 告警显示 正常显示 运算符 触发告警值 恢复告警值
    //创建设备测点映射表表头
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 0, ExcelLabel::Label_gj_Spot_ID, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 1, ExcelLabel::Label_gj_Spot_Name, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 2, ExcelLabel::Label_Third_Spot_ID, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 3, ExcelLabel::Label_Third_Spot_Name, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 4, ExcelLabel::Label_Unit, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 5, ExcelLabel::Label_Alarm_Display, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 6, ExcelLabel::Label_Resum_Display, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 7, ExcelLabel::Label_Operator, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 8, ExcelLabel::Label_Trigger_Value, NULL);
    worksheet_write_string(deviceWorksheet, deviceRowIndex, 9, ExcelLabel::Label_Resum_Value, NULL);

    //解析点表内部测点
    for (size_t j = 0, spotsArraySize = spotsArray.size(); j < spotsArraySize; j++) {
      deviceRowIndex++;
      auto& spotInfo = spotsArray[j];
      std::string spotID = spotInfo["id"];
      std::string spotName = spotInfo["name"];
      std::string spotUnit = spotInfo["unit"];

      worksheet_write_string(deviceWorksheet, deviceRowIndex, gj_spot_id, spotID.c_str(), NULL);
      worksheet_write_string(deviceWorksheet, deviceRowIndex, gj_spot_name, spotName.c_str(), NULL);
      worksheet_write_string(deviceWorksheet, deviceRowIndex, spot_unit, spotUnit.c_str(), NULL);
    }
  }

  workbook_close(workbook);
}

void FileMgr::UpdateResource(const std::string& targetPath, const nlohmann::json& resJson) {
  //读取设备映射信息表，检查是否存在对应的设备表

  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  auto workbook = doc.workbook();
  std::set<std::string> deviceTypes;
  if (!doc.workbook().sheetExists(ExcelLabel::Sheet_Resource)) {
    Warn("kuaimqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
    doc.close();
    //直接生成新的
    SaveResource(targetPath, resJson);
    return;
  }

  //检查已加载的
  auto deviceTypesheet = workbook.worksheet(ExcelLabel::Sheet_Resource);
  for (auto iter = ++(deviceTypesheet.rows().begin()); iter != deviceTypesheet.rows().end(); iter++) {
    auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
    if (valList.size() > gj_device_type) {
      deviceTypes.emplace(valList[gj_device_type]);
    }
  }
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    const nlohmann::json& resourceGroup = resJson[i];
    std::string devicetype = resourceGroup["device_type"];
    const nlohmann::json& devicesArray = resourceGroup["devices"];
    const nlohmann::json& deviceBaseInfo = devicesArray[0];
    std::string deviceName = deviceBaseInfo["attributes"]["name"];
    if (deviceTypes.find(devicetype) == deviceTypes.end()) {
      size_t sheetSize = deviceTypesheet.rowCount();
      deviceTypesheet.cell(sheetSize + 1, gj_device_type + 1).value() = devicetype;
      deviceTypesheet.cell(sheetSize + 1, gj_device_name + 1).value() = deviceName;
    }
    //没有就创建设备表再更新
    if (!workbook.sheetExists(devicetype)) {
      workbook.addWorksheet(devicetype);

    auto deviceSheet = workbook.worksheet(devicetype);
    //添加表头
    deviceSheet.cell(1, gj_spot_id + 1).value() = std::string(ExcelLabel::Label_gj_Spot_ID);
    deviceSheet.cell(1, gj_spot_name + 1).value() = std::string(ExcelLabel::Label_gj_Spot_Name);
    deviceSheet.cell(1, third_spot_id + 1).value() = std::string(ExcelLabel::Label_Third_Spot_ID);
    deviceSheet.cell(1, third_spot_name + 1).value() = std::string(ExcelLabel::Label_Third_Spot_Name);
    deviceSheet.cell(1, spot_unit + 1).value() = std::string(ExcelLabel::Label_Unit);
    deviceSheet.cell(1, alarm_display + 1).value() = std::string(ExcelLabel::Label_Alarm_Display);
    deviceSheet.cell(1, resum_display + 1).value() = std::string(ExcelLabel::Label_Resum_Display);
    deviceSheet.cell(1, alarm_opreator + 1).value() = std::string(ExcelLabel::Label_Operator);
    deviceSheet.cell(1, trigger_value + 1).value() = std::string(ExcelLabel::Label_Trigger_Value);
    deviceSheet.cell(1, resum_value + 1).value() = std::string(ExcelLabel::Label_Resum_Value);

    //填充测点
    uint rowIndex = 1;
    const nlohmann::json& spotsArray = resourceGroup["spots"];
    for (uint j = 0, spotSize = spotsArray.size(); j < spotSize; j++) {
      rowIndex++;
      const nlohmann::json& spotJson = spotsArray[j];
      std::string spotID = spotJson["id"];
      std::string spotName = spotJson["name"];
      std::string spotUnit = spotJson["unit"];
      deviceSheet.cell(rowIndex, gj_spot_id + 1).value() = spotID;
      deviceSheet.cell(rowIndex, gj_spot_name + 1).value() = spotName;
      if (!spotUnit.empty()) {
        deviceSheet.cell(rowIndex, spot_unit + 1).value() = spot_unit;
      }
    }
    }
    //删除配置表中有但是下层点表没有的测定
    // for (; rowIndex < deviceSheet.rowCount(); rowIndex++) {
    //   deviceSheet.row(rowIndex).values().clear();
    // }
  }
  doc.save();
  doc.close();
}

void FileMgr::UpdateResource(const std::string& targetPath, const std::set<std::string>& deviceTypes, const nlohmann::json& resJson) {
  //读取设备映射信息表，检查是否存在对应的设备表
  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  auto workbook = doc.workbook();
  std::set<std::string_view> deviceTypesSet;
  if (!doc.workbook().sheetExists(ExcelLabel::Sheet_Resource)) {
    Warn("kuaimqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
    doc.close();
    //直接生成新的
    SaveResource(targetPath, resJson);
    return;
  }

  auto deviceTypesheet = workbook.worksheet(ExcelLabel::Sheet_Resource);
  for (auto iter = ++(deviceTypesheet.rows().begin()); iter != deviceTypesheet.rows().end(); iter++) {
    auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
    deviceTypesSet.emplace(valList[gj_device_type]);
  }

  //检查已加载的
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    const nlohmann::json& resourceGroup = resJson[i];
    std::string devicetype = resourceGroup["device_type"];
    if (deviceTypes.find(devicetype) == deviceTypes.end()) {
      continue;
    }
    //没有就创建设备表，有也要全量更新
    if (!workbook.sheetExists(devicetype)) {
      workbook.addWorksheet(devicetype);
    }
    auto deviceSheet = workbook.worksheet(devicetype);
    //添加表头
    deviceSheet.cell(0, gj_spot_id).value() = std::string(ExcelLabel::Label_gj_Spot_ID);
    deviceSheet.cell(0, gj_spot_name).value() = std::string(ExcelLabel::Label_gj_Spot_Name);
    deviceSheet.cell(0, third_spot_id).value() = std::string(ExcelLabel::Label_Third_Spot_ID);
    deviceSheet.cell(0, third_spot_name).value() = std::string(ExcelLabel::Label_Third_Spot_Name);
    deviceSheet.cell(0, spot_unit).value() = std::string(ExcelLabel::Label_Unit);
    deviceSheet.cell(0, alarm_display).value() = std::string(ExcelLabel::Label_Alarm_Display);
    deviceSheet.cell(0, resum_display).value() = std::string(ExcelLabel::Label_Resum_Display);
    deviceSheet.cell(0, alarm_opreator).value() = std::string(ExcelLabel::Label_Operator);
    deviceSheet.cell(0, trigger_value).value() = std::string(ExcelLabel::Label_Trigger_Value);
    deviceSheet.cell(0, resum_value).value() = std::string(ExcelLabel::Label_Resum_Value);

    //填充测点
    uint rowIndex = 0;
    const nlohmann::json& spotsArray = resourceGroup["spots"];
    for (uint j = 0, spotSize = spotsArray.size(); j < spotSize; j++) {
      rowIndex++;
      const nlohmann::json& spotJson = spotsArray[j];
      std::string spotID = spotJson["id"];
      std::string spotName = spotJson["name"];
      std::string spotUnit = spotJson["unit"];
      deviceSheet.cell(rowIndex, gj_spot_id).value() = spotID;
      deviceSheet.cell(rowIndex, gj_spot_name).value() = spotName;
      if (!spotUnit.empty()) {
        deviceSheet.cell(rowIndex, spot_unit).value() = spot_unit;
      }
    }
  }
  doc.save();
  doc.close();
}
std::unordered_map<std::string, std::vector<std::string>> FileMgr::GetDeviceInfo(const std::string& targetPath) {
  std::unordered_map<std::string, std::vector<std::string>> deviceInfo;
  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  auto workbook = doc.workbook();
  if (!doc.workbook().sheetExists(ExcelLabel::Sheet_Resource)) {
    Warn("kuaimqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
    doc.close();
    //直接生成新的
    return deviceInfo;
  }
  auto deviceTypeSheet = workbook.worksheet(ExcelLabel::Sheet_Resource);

  for (auto iter = ++(deviceTypeSheet.rows().begin()); (iter != deviceTypeSheet.rows().end()); iter++) {
    auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
    if (valList.empty()) {
      break;
    }

    //点表驱动类型与第三方设备类型都存在
    if (valList[gj_device_type].type() == OpenXLSX::XLValueType::String &&
        (valList[third_device_type].type() == OpenXLSX::XLValueType::String || valList[third_device_type].type() == OpenXLSX::XLValueType::Integer)) {
      std::vector<std::string> temVal;
      for (auto& cellVal : valList) {
        switch (cellVal.type()) {
          case OpenXLSX::XLValueType::String: {
            temVal.push_back(cellVal.get<std::string>());
            break;
          }
          case OpenXLSX::XLValueType::Integer: {
            temVal.push_back(std::to_string(cellVal.get<int64_t>()));
            break;
          }
          case OpenXLSX::XLValueType::Float: {
            temVal.push_back(std::to_string(cellVal.get<float>()));
            break;
          }
          //其他不符合的类型视为空，不读取
          default:
            temVal.push_back("");
            break;
        }
      }
      deviceInfo.emplace(valList[gj_device_type], temVal);
    } else {
      //缺少点表类型和第三方类型则跳过
      continue;
    }
  }
  doc.close();
  return deviceInfo;
}

std::unordered_map<std::string, std::vector<std::string>> FileMgr::getSpotInfo(const std::string& targetPath, const nlohmann::json& resJson) {
  std::unordered_map<std::string, std::vector<std::string>> spotInfo;
  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  std::vector<std::string> devices;
  for (size_t i = 0; i < resJson.size(); i++) {
    const nlohmann::json& resourceGroup = resJson[i];
    std::string deviceType = resourceGroup["device_type"];
    devices.push_back(std::move(deviceType));
  }
  auto workbook = doc.workbook();
  for (auto& deviceType : devices) {
    if (!workbook.sheetExists(deviceType)) {
      continue;
    }

    auto worksheet = workbook.worksheet(deviceType);
    for (auto iter = ++(worksheet.rows().begin()); iter != worksheet.rows().end(); iter++) {
      auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
      if (valList.empty()) {
        break;
      }
      //测点ID与第三方测点ID都存在
      if (valList[gj_spot_id].type() != OpenXLSX::XLValueType::Empty & valList[third_spot_id].type() != OpenXLSX::XLValueType::Empty) {
        std::vector<std::string> temVal;
        for (auto& cellVal : valList) {
          switch (cellVal.type()) {
            case OpenXLSX::XLValueType::String: {
              temVal.push_back(cellVal.get<std::string>());
              break;
            }
            case OpenXLSX::XLValueType::Integer: {
              temVal.push_back(std::to_string(cellVal.get<int64_t>()));
              break;
            }
            case OpenXLSX::XLValueType::Float: {
              temVal.push_back(std::to_string(cellVal.get<float>()));
              break;
            }
            case OpenXLSX::XLValueType::Boolean: {
              temVal.push_back(std::to_string(cellVal.get<bool>()));
            }
            //其他不符合的类型视为空，不读取
            default:
              temVal.push_back("");
              break;
          }
        }
        //后面数据为空要不齐到单位列
        for (size_t i = temVal.size(); i < spot_unit + 1; i++) {
          temVal.push_back("");
        }
        std::string key = deviceType + "_" + temVal[gj_spot_id];
        //当已经存在相同测点时，只追加告警规则部分
        if (spotInfo.find(key) != spotInfo.end()) {
          //告警内容不完整不追加
          if (temVal.size() < 10) {
            continue;
          } else {
            if (temVal.size() > 10) {
              temVal.erase(temVal.begin() + 10, temVal.end());
            }
            auto& vec = spotInfo[key];
            size_t size = vec.size();
            if (size <= 5) {
              vec.insert(vec.end(), temVal.begin() + size, temVal.end());
            } else if (size == 10) {
              vec.insert(vec.end(), temVal.begin() + 5, temVal.end());
            } else if (size > 5 && size < 10) {
              vec = temVal;
            } else if (size > 10) {
              auto beginIter = vec.begin() + 10;
              auto endIter = vec.end();
              vec.erase(beginIter, endIter);
              vec.insert(vec.end(), temVal.begin() + 5, temVal.end());
            } else {
              continue;
            }
          }
        } else {
          spotInfo.emplace(std::move(key), temVal);
        }
      } else {
        //缺少测点ID与第三方测点ID则跳过
        continue;
      }
    }
  }
  return spotInfo;
}

nlohmann::json FileMgr::GetDefaultMapper(const std::string& filePath) {
  nlohmann::json res;
  if (Exist(filePath)) {
    std::ifstream ifStream(filePath);
    try {
      res = std::move(nlohmann::json::parse(ifStream));
    } catch (const std::exception& e) {
      Error("GetMappingTable from: {} error:{}", filePath, e.what());
    }
    ifStream.close();
  } else {
    Info("Mapping Table not exist, return empty!");
  }
  return res;
}

void FileMgr::Trim(std::string& str) {
  std::string blanks("\u0000");
  str.erase(std::remove(str.begin(), str.end(), '\0'), str.end());
}

}  // namespace xboard
}  // namespace xbrother