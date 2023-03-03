#include "iec_resource_manager.h"

#include <malloc.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <exception>
#include <fstream>
#include <functional>
#include <iostream>
#include <thread>

#include "north_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

using defer = std::shared_ptr<void>;
namespace xbrother {
namespace xboard {
IEC61850ResourceManager::IEC61850ResourceManager(/* args */) {
  cfg = std::make_shared<Iecconfig>();
  std::string configFile =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/IEC61850North/"
      "config.json";
#else
      "/xbrother/app/xtemplate/norths/IEC61850North/config.json";
#endif
  if (!Loadconfig(configFile)) {
    Info("load config file failed!");
  }
  //初始化映射表
  ref_resource_map =
      std::vector<std::unordered_map<std::string, std::string>>();
  resource_ref_map =
      std::vector<std::map<std::string, std::vector<std::string>>>();
  ref_symbol_map = std::unordered_map<std::string, bool>();
  ref_link_map = std::unordered_map<std::string, std::string>();
  link_model_map = std::unordered_map<std::string, std::string>();
}

IEC61850ResourceManager::~IEC61850ResourceManager() {}

bool IEC61850ResourceManager::ParseXlsx(const std::string& filepath) {
  //利用shared指针空指针加删除器的构造方式在解析结束清理内存碎片
  defer _{nullptr, [](...) { malloc_trim(0); }};
  try {
    OpenXLSX::XLDocument doc;
    std::unordered_map<std::string, std::string> reference =
        std::unordered_map<std::string, std::string>();
    std::map<std::string, std::vector<std::string>> u_reference =
        std::map<std::string, std::vector<std::string>>();
    doc.open(filepath);
    if (doc.workbook().sheetExists("YC")) {
      auto sheet = doc.workbook().worksheet("YC");
      //读取遥测表
      if (!readSheet(sheet)) {
        Error("read sheet YC failed");
      }
    }
    if (doc.workbook().sheetExists("YX")) {
      auto sheet = doc.workbook().worksheet("YX");
      if (!readSheet(sheet)) {
        Error("read sheet YX failed");
      }
      for (auto iter = (++sheet.rows().begin()); iter != sheet.rows().end();
           iter++) {
        auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
        ref_symbol_map.emplace(MakeString(valList[4]),
                               valList[8]);  // DA的引用和是否取反存入map
        ref_link_map.emplace(
            MakeString(valList[4]),
            MakeString(valList[9]));  // DA的引用和关联引用存入map
        link_model_map.emplace(MakeString(valList[4]),
                               valList[10]);  // DA的引用和关联模式存入map
      }
    }
    if (doc.workbook().sheetExists("YK")) {
      auto sheet = doc.workbook().worksheet("YK");
      //读取遥信表
      if (!readSheet(sheet)) {
        Error("read sheet YK failed");
      }
    }
    if (doc.workbook().sheetExists("YT")) {
      auto sheet = doc.workbook().worksheet("YT");
      if (!readSheet(sheet)) {
        Info("read sheet YT failed");
      }
    }
    doc.close();
  } catch (const std::exception& e) {
    Info("iec61850north  parese file error :{}", e.what());
    return false;
  }
  if (ref_resource_map.empty() || resource_ref_map.empty()) {
    return false;
  } else {
    return true;
  }
}

bool IEC61850ResourceManager::readSheet(OpenXLSX::XLWorksheet& sheet) {

  std::unordered_map<std::string, std::string> ref_to_spot =
      std::unordered_map<std::string, std::string>();
  std::map<std::string, std::vector<std::string>> spot_to_ref =
      std::map<std::string, std::vector<std::string>>();
  try {
    for (auto iter = (++sheet.rows().begin()); iter != sheet.rows().end();
         iter++) {
      auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
      ref_to_spot.emplace(MakeString(valList[4]), valList[6]);
      auto vec = spot_to_ref.find(valList[6]);
      if (vec != spot_to_ref.end()) {
        auto tem = vec->second;
        tem.emplace_back(MakeString(valList[4]));
        spot_to_ref[valList[6]] = tem;
      } else {
        std::vector<std::string> tem = std::vector<std::string>();
        tem.emplace_back(MakeString(valList[4]));
        spot_to_ref.emplace(valList[6], tem);
      }
    }

    ref_resource_map.emplace_back(ref_to_spot);
    resource_ref_map.emplace_back(spot_to_ref);
  } catch (const std::exception& ex) {
    return false;
  }
  return true;
}

std::string IEC61850ResourceManager::MakeString(const std::string& str) {
  std::string line;
  line = str;
  if (line.length() < 4) return line;
  for (uint i = 3; i < line.length(); i++) {
    if (line[i] == '$' && line[i + 1] == 'M' && line[i + 2] == 'X' &&
        line[i + 3] == '$') {
      line.erase(i, 4);
      line.insert(i, ".");
      // line = "TEMPLATE" + line + ".mag.f";
      replace(line.begin(), line.end(), '$', '.');
      line = serverName + line + ".mag.f";
      return line;
    } else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'T' &&
               line[i + 3] == '$') {
      line.erase(i, 4);
      line.insert(i, ".");
      line = serverName + line + ".stVal";
      return line;
    } else if (line[i] == '$' && line[i + 1] == 'C' && line[i + 2] == 'O' &&
               line[i + 3] == '$') {
      line.erase(i, 4);
      line.insert(i, ".");
      replace(line.begin(), line.end(), '$', '.');
      line = serverName + line;
      return line;
    } else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'P' &&
               line[i + 3] == '$') {
      line.erase(i, 4);
      line.insert(i, ".");
      replace(line.begin(), line.end(), '$', '.');
      line = serverName + line;
      return line;
    } else if (line[i] == '$' && line[i + 1] == 'D' && line[i + 2] == 'C' &&
               line[i + 3] == '$') {
      line.erase(i, 4);
      line.insert(i, ".");
      replace(line.begin(), line.end(), '$', '.');
      line = serverName + line;
      return line;
    }
  }
  return line;
}

bool IEC61850ResourceManager::Loadconfig(const std::string& config_file) {
  std::string file = config_file;
  // #if defined(__x86_64)
  // cfg->cfgPath =
  //     "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/IEC61850North/xbrother.cfg";
  // cfg->logPath = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/IEC61850North/";
  // cfg->xlsxPath =
  //     "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/IEC61850North/datamap.xlsx";
  // cfg->temXlsxPath =
  //     "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/IEC61850North/tem_datamap.xlsx";
  // cfg->TCPport = "102";
  // #else
  try {
    xpack::json::decode_file(file, *cfg);
  } catch (const std::exception e) {
    Info("iec61850 north parse config file failed!");
    return false;
  }
  // #endif
  return true;
}

void IEC61850ResourceManager::setServerName(const std::string& name){
  serverName = name;
}
void IEC61850ResourceManager::cleanData() {
  ref_link_map.clear();
  ref_resource_map.clear();
  resource_ref_map.clear();
  ref_symbol_map.clear();
  link_model_map.clear();
}

bool IEC61850ResourceManager::checkDataMap(const std::string& temFile) {
  ////在解析结束清理内存碎片
  defer _{nullptr, [](...) { malloc_trim(0); }};
  try {
    OpenXLSX::XLDocument doc;
    doc.open(temFile);
    if (!checkSheet(ExcelLabel::Sheet_YC, doc)) return false;
    if (!checkSheet(ExcelLabel::Sheet_YX, doc)) return false;
    if (!checkSheet(ExcelLabel::Sheet_YK, doc)) return false;
    if (!checkSheet(ExcelLabel::Sheet_YT, doc)) return false;
    doc.close();
  } catch (std::exception& e) {
    return false;
  }
  return true;
}

void IEC61850ResourceManager::getHeader(std::vector<std::string>& headers) {
  headers = {ExcelLabel::Label_Num,       ExcelLabel::Label_LD,  ExcelLabel::Label_LN,
             ExcelLabel::Label_INST,      ExcelLabel::Label_Ref, ExcelLabel::Label_sAddr,
             ExcelLabel::Label_ResourceID};
}

bool IEC61850ResourceManager::checkSheet(const std::string& sheetName, OpenXLSX::XLDocument& doc) {
  if (doc.workbook().sheetExists(sheetName)) {
    auto sheet = doc.workbook().worksheet(sheetName);
    auto row = sheet.row(1);
    auto colValues = std::vector<OpenXLSX::XLCellValue>(row.values());
    if (colValues.empty()) return false;
    std::vector<std::string> headers;
    getHeader(headers);
    for (int i = 0, n = headers.size(); i < n; ++i) {
      if (headers[i] != (std::string)colValues[i]) {
        return false;
      }
    }
    return true;
  } else
    return false;
}

// bool IEC61850ResourceManager::check(std::string& temFile) {
//   if (checkDataMap(temFile)) {
//     std::string mvCommand = "mv " + temFile + " " + cfg->xlsxPath;
//     system(mvCommand.c_str());
//     return true;
//   } else {
//     unlink(temFile.c_str());
//     return false;
//   }
// }

}  // namespace xboard
}  // namespace xbrother