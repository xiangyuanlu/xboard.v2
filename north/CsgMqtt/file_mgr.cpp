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
bool FileMgr::Rm(const std::string& filePath) { return remove(filePath.c_str()) == 0; }


// TODO:校验后去除前后空格、校验静态点表
bool FileMgr::Valid(const std::string& oriFilePath, std::string& resMsg, bool deepCheck) {
  return false;
}

void FileMgr::GetResourceHeader(std::vector<std::string>& headers) {
  headers = {
      ExcelLabel::Sheet_Resource, ExcelLabel::Label_gj_Device_ID, ExcelLabel::Label_gj_Device_Name,
      ExcelLabel::Label_Third_Device_ID, ExcelLabel::Label_Third_Device_Name, ExcelLabel::Label_gj_Spot_ID,
      ExcelLabel::Label_gj_Spot_Name, ExcelLabel::Label_Third_Spot_ID, ExcelLabel::Label_Third_Spot_Name};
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
  rowIndex++;
  Error("FileMgr::SaveResource resJson size {}", resJson.size());
  //进度1/4-1/2
  //为满足导出默认点表时总是导出全量资源，映射表中可能尚未记录新增设备信息
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    try {
      //如果有该设备类型,至少有一组测点和一个设备
      const nlohmann::json& resourceGroup = resJson[i];
      const nlohmann::json& devicesArray = resourceGroup["devices"];
      const nlohmann::json& spotsArray = resourceGroup["spots"];
      std::string deviceName = "";
      std::string deviceType = resourceGroup["device_type"];
      // 设备信息表要保存所有的设备
      Error("FileMgr::SaveResource devicesArray size {}", devicesArray.size());
      for (size_t i = 0; i < devicesArray.size(); i++)
      {
        const nlohmann::json& deviceBaseInfo = devicesArray[i];
        deviceName = deviceBaseInfo["attributes"]["name"];
        //写入设备类型和名称
        int rownum = rowIndex++;
        worksheet_write_string(worksheet, rownum, 0, deviceType.c_str(), NULL);
        worksheet_write_string(worksheet, rownum, 1, deviceName.c_str(), NULL);
      }

      //为该类型设备创建sheet
      int deviceRowIndex = 0;
      lxw_worksheet* deviceWorksheet = workbook_add_worksheet(workbook, deviceType.c_str());
      // 0          1           2            3             4   5      6       7     8       9
      // A          B           C            D             E   F      G       H     I       J
      //共济测点序号  共济测点名称  第三方测点序号 第三方测点名称
      //创建设备测点映射表表头
      worksheet_write_string(deviceWorksheet, deviceRowIndex, 0, ExcelLabel::Label_gj_Spot_ID, NULL);
      worksheet_write_string(deviceWorksheet, deviceRowIndex, 1, ExcelLabel::Label_gj_Spot_Name, NULL);
      worksheet_write_string(deviceWorksheet, deviceRowIndex, 2, ExcelLabel::Label_Third_Spot_ID, NULL);
      worksheet_write_string(deviceWorksheet, deviceRowIndex, 3, ExcelLabel::Label_Third_Spot_Name, NULL);
      Error("FileMgr::SaveResource spotsArray size {}", spotsArray.size());
      //解析点表内部测点
      for (size_t j = 0, spotsArraySize = spotsArray.size(); j < spotsArraySize; j++) {
        deviceRowIndex++;
        auto& spotInfo = spotsArray[j];
        std::string spotID = spotInfo["id"];
        std::string spotIDWithDeviceType = deviceType + "_" + spotID;
        std::string spotName = spotInfo["name"];

        worksheet_write_string(deviceWorksheet, deviceRowIndex, gj_spot_id, spotIDWithDeviceType.c_str(), NULL);
        worksheet_write_string(deviceWorksheet, deviceRowIndex, gj_spot_name, spotName.c_str(), NULL);
      }
    } catch (const nlohmann::json::exception& e) {
      Error("FileMgr::SaveResource JSON error: {} (type_error.305 means trying to use string key on array)", e.what());
    } catch(...) {
      Error("FileMgr::SaveResource unkown error");
    }
  }

  Error("FileMgr::SaveResource success");

  workbook_close(workbook);
  Error("FileMgr::SaveResource close success");
}

void FileMgr::UpdateResource(const std::string& targetPath, const nlohmann::json& resJson) {
  //读取设备映射信息表，检查是否存在对应的设备表

  try {
    // 检查 resJson 是否为数组
    if (!resJson.is_array()) {
      Error("FileMgr::UpdateResource resJson is not an array, type: {}", resJson.type_name());
      return;
    }
    
    OpenXLSX::XLDocument doc;
    doc.open(targetPath);
    auto workbook = doc.workbook();
    std::set<std::string> deviceTypes;
    std::set<std::string> deviceNames;
    if (!doc.workbook().sheetExists(ExcelLabel::Sheet_Resource)) {
      Warn("csgmqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
      doc.close();
      //直接生成新的
      SaveResource(targetPath, resJson);
      return;
    }
    Error("FileMgr::UpdateResource step 1");
    //检查已加载的
    auto deviceTypesheet = workbook.worksheet(ExcelLabel::Sheet_Resource);
    for (auto iter = ++(deviceTypesheet.rows().begin()); iter != deviceTypesheet.rows().end(); iter++) {
      auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
      if (valList.size() > gj_device_name) {
        deviceTypes.emplace(valList[gj_device_type]);
        deviceNames.emplace(valList[gj_device_name]);
      }
    }
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    const nlohmann::json& resourceGroup = resJson[i];
    
    // 检查 resourceGroup 是否为对象
    if (!resourceGroup.is_object()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] is not an object, type: {}", i, resourceGroup.type_name());
      continue;
    }
    
    // 检查 device_type 字段
    if (!resourceGroup.contains("device_type") || !resourceGroup["device_type"].is_string()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] missing device_type or invalid type", i);
      continue;
    }
    std::string devicetype = resourceGroup["device_type"];
    
    // 检查 devices 字段
    if (!resourceGroup.contains("devices") || !resourceGroup["devices"].is_array()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] missing devices or not array", i);
      continue;
    }
    const nlohmann::json& devicesArray = resourceGroup["devices"];
    
    // 检查 devices 数组是否为空
    if (devicesArray.empty()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] devices array is empty", i);
      continue;
    }
    
    // 检查第一个设备是否为对象
    if (!devicesArray[0].is_object()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] devices[0] is not an object", i);
      continue;
    }
    const nlohmann::json& deviceBaseInfo = devicesArray[0];
    
    // 检查 attributes 字段
    if (!deviceBaseInfo.contains("attributes") || !deviceBaseInfo["attributes"].is_object()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] devices[0] missing attributes or not object", i);
      continue;
    }
    
    // 检查 name 字段
    if (!deviceBaseInfo["attributes"].contains("name") || !deviceBaseInfo["attributes"]["name"].is_string()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] devices[0] missing name or invalid type", i);
      continue;
    }
    std::string deviceName = deviceBaseInfo["attributes"]["name"];
    if (deviceNames.find(deviceName) == deviceNames.end()) {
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

    //填充测点
    uint rowIndex = 1;
    
    // 检查 spots 字段
    if (!resourceGroup.contains("spots") || !resourceGroup["spots"].is_array()) {
      Error("FileMgr::UpdateResource resourceGroup[{}] missing spots or not array", i);
      continue;
    }
    const nlohmann::json& spotsArray = resourceGroup["spots"];
    
    for (uint j = 0, spotSize = spotsArray.size(); j < spotSize; j++) {
      rowIndex++;
      const nlohmann::json& spotJson = spotsArray[j];
      
      // 检查 spot 是否为对象
      if (!spotJson.is_object()) {
        Error("FileMgr::UpdateResource resourceGroup[{}] spot[{}] is not an object", i, j);
        continue;
      }
      
      // 检查 id 字段
      if (!spotJson.contains("id") || !spotJson["id"].is_string()) {
        Error("FileMgr::UpdateResource resourceGroup[{}] spot[{}] missing id or invalid type", i, j);
        continue;
      }
      std::string spotID = spotJson["id"];
      
      // 检查 name 字段（可选）
      std::string spotName = spotJson.contains("name") && spotJson["name"].is_string() 
                             ? spotJson["name"].get<std::string>() : "";
      
      // 检查 unit 字段（可选）
      std::string spotUnit = spotJson.contains("unit") && spotJson["unit"].is_string() 
                             ? spotJson["unit"].get<std::string>() : "";
      deviceSheet.cell(rowIndex, gj_spot_id + 1).value() = spotID;
      deviceSheet.cell(rowIndex, gj_spot_name + 1).value() = spotName;
    }
    }
    //删除配置表中有但是下层点表没有的测定
    // for (; rowIndex < deviceSheet.rowCount(); rowIndex++) {
    //   deviceSheet.row(rowIndex).values().clear();
    // }
  }
    Error("FileMgr::UpdateResource success");
    try {
      doc.save();
      Error("FileMgr::UpdateResource save success");
      doc.close();
    } catch (const std::exception &e) {
      Error("FileMgr::UpdateResource Errors occur:{}", e.what());
    }
    Error("FileMgr::UpdateResource close success");
  } catch (const nlohmann::json::exception& e) {
    Error("FileMgr::UpdateResource JSON error: {} (type_error.305 means trying to use string key on array)", e.what());
    Error("FileMgr::UpdateResource resJson dump: {}", resJson.dump());
  } catch (const std::exception& e) {
    Error("FileMgr::UpdateResource error: {}", e.what());
  }
}

void FileMgr::UpdateResource(const std::string& targetPath, const std::set<std::string>& deviceTypes, const nlohmann::json& resJson) {
  //读取设备映射信息表，检查是否存在对应的设备表
  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  auto workbook = doc.workbook();
  std::set<std::string_view> deviceTypesSet;
  std::set<std::string> deviceNames;
  if (!doc.workbook().sheetExists(ExcelLabel::Sheet_Resource)) {
    Warn("csgmqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
    doc.close();
    //直接生成新的
    SaveResource(targetPath, resJson);
    return;
  }

  auto deviceTypesheet = workbook.worksheet(ExcelLabel::Sheet_Resource);
  for (auto iter = ++(deviceTypesheet.rows().begin()); iter != deviceTypesheet.rows().end(); iter++) {
    auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
    deviceTypesSet.emplace(valList[gj_device_type]);
    deviceNames.emplace(valList[gj_device_name]);
  }
  try {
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
      //填充测点
      uint rowIndex = 0;
      const nlohmann::json& spotsArray = resourceGroup["spots"];
      for (uint j = 0, spotSize = spotsArray.size(); j < spotSize; j++) {
        rowIndex++;
        const nlohmann::json& spotJson = spotsArray[j];
        std::string spotID = spotJson["id"];
        std::string spotName = spotJson["name"];
        deviceSheet.cell(rowIndex, gj_spot_id).value() = spotID;
        deviceSheet.cell(rowIndex, gj_spot_name).value() = spotName;
      }
    }
  } catch (const nlohmann::json::exception& e) {
    Error("FileMgr::UpdateResource JSON error: {} (type_error.305 means trying to use string key on array)", e.what());
  } catch(...) {
    Error("FileMgr::UpdateResource unkown error");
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
    Warn("csgmqtt north {} do not have sheet:{}", targetPath, std::string(ExcelLabel::Sheet_Resource));
    doc.close();
    //直接生成新的
    return deviceInfo;
  }
  auto deviceTypeSheet = workbook.worksheet(ExcelLabel::Sheet_Resource);
  int count = 0;
  for (auto iter = ++(deviceTypeSheet.rows().begin()); (iter != deviceTypeSheet.rows().end()); iter++) {
    auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
    if (valList.empty()) {
      break;
    }

    //点表驱动类型与第三方设备类型都存在
    if (valList[gj_device_type].type() == OpenXLSX::XLValueType::String && valList[gj_device_name].type() == OpenXLSX::XLValueType::String &&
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
      //Error("csgmqtt north GetDeviceInfo process {}", count);
      deviceInfo.emplace(valList[gj_device_name], temVal);
    } else {
      //缺少点表类型和第三方类型则跳过
      continue;
    }
    count++;
  }
  doc.close();
  Error("csgmqtt north GetDeviceInfo success");
  return deviceInfo;
}

std::unordered_map<std::string, std::vector<std::string>> FileMgr::getSpotInfo(const std::string& targetPath, const nlohmann::json& resJson) {
  std::unordered_map<std::string, std::vector<std::string>> spotInfo;
  OpenXLSX::XLDocument doc;
  doc.open(targetPath);
  std::vector<std::string> devices;
  try {
    for (size_t i = 0; i < resJson.size(); i++) {
      const nlohmann::json& resourceGroup = resJson[i];
      std::string deviceType = resourceGroup["device_type"];
      devices.push_back(std::move(deviceType));
    }
  } catch (const nlohmann::json::exception& e) {
    Error("FileMgr::getSpotInfo JSON error: {} (type_error.305 means trying to use string key on array)", e.what());
    return spotInfo;
  } catch(...) {
    Error("FileMgr::getSpotInfo unkown error");
    return spotInfo;
  }
  auto workbook = doc.workbook();
  Error("csgmqtt north getSpotInfo deviceType num {}", devices.size());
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
        spotInfo.emplace(valList[gj_spot_id], temVal);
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