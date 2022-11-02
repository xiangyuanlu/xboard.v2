#include "mib_file.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <regex>
namespace xbrother {
namespace xboard {

bool MibFile::Exist(const std::string& filePath) {
  return access(filePath.c_str(), F_OK) == 0;
}

// 0         1       3       4       5       6       9       10
// A         B       D       E       F       G       J       K
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数
// TODO:校验后去除前后空格
int MibFile::Valid(const std::string& filePath, bool deepCheck) {
  if (!Exist(filePath)) return FileCode::Not_Exist;
  try {
    OpenXLSX::XLDocument doc;
    doc.open(filePath);
    if (doc.workbook().sheetCount() < 1) return FileCode::Invalid_Sheet;
    auto resourceSheet =
        doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
    //************校验表头
    auto row = resourceSheet.row(1);
    auto colValues = std::vector<OpenXLSX::XLCellValue>(row.values());
    if (colValues.empty()) return FileCode::Invalid_Header;
    std::vector<std::string> headers;
    GetResourceHeader(headers);
    for (int i = 0, n = headers.size(); i < n; ++i) {
      if (headers[i] != (std::string)colValues[i]) {
        return FileCode::Invalid_Header;
      }
    }
    if (!deepCheck) return FileCode::Valid;
    //************校验表格内容
    auto rows = resourceSheet.rows();
    // oid：数字和点组合
    auto oidRegex = std::regex("(\\s|.?\\d+)(.(\\d+))+");
    //以下内容本来不允许修改，但会使用到，做一些基础格式校验
    //设备编码：-_#$,.() 数字 字母 汉字
    auto deviceIDRegex = std::regex("([-_#$,.\\(\\)\\*\\s\\w\u4e00-\u9fa5]*)+");
    // sid：数字_数字。。。
    auto sidRegex = std::regex("(\\d+_)*\\d+");
    // 读写权限：r w rw
    // auto accessRegex = std::regex("r|w|rw");
    //值类型暂不做校验，错误类型一律视为DisplayString
    for (auto rowIt = ++rows.begin(); rowIt != rows.end(); ++rowIt) {
      colValues = std::vector<OpenXLSX::XLCellValue>(rowIt->values());
      //只允许出现整行空行
      if (colValues.empty()) continue;
      std::string deviceID = colValues[1];
      std::string OID = colValues[3];
      if (OID.empty() || deviceID.empty()) return rowIt->rowNumber();
      if (!std::regex_match(OID, oidRegex) ||
          !std::regex_match(deviceID, deviceIDRegex))
        return rowIt->rowNumber();
      //设备的sid为空
      std::string SID = colValues[5];
      if (!SID.empty() && !std::regex_match(SID, sidRegex))
        return rowIt->rowNumber();
      ;
    }
  } catch (const std::exception& e) {
    //文件格式或者内容问题，很有可能导致崩溃
    return FileCode::Not_File;
  }
  return FileCode::Valid;
}

void MibFile::GetResourceHeader(std::vector<std::string>& headers) {
  headers = {ExcelLabel::Label_Device_Name,    ExcelLabel::Label_Device_ID,
             ExcelLabel::Label_Spot_Name,      ExcelLabel::Label_Spot_OID,
             ExcelLabel::Label_Value_Type,     ExcelLabel::Label_Spot_ID,
             ExcelLabel::Label_Access,         ExcelLabel::Label_Unit,
             ExcelLabel::Label_Value_Enum,     ExcelLabel::Label_Device_Type,
             ExcelLabel::Label_Transfer_Params};
}

void MibFile::GetStaticHeader(std::vector<std::string>& headers) {
  headers = {ExcelLabel::Label_Spot_Name,    ExcelLabel::Label_Spot_OID_Read,
             ExcelLabel::Label_Value_Type,   ExcelLabel::Label_Spot_ID,
             ExcelLabel::Label_Static_Value, ExcelLabel::Label_Access,
             ExcelLabel::Label_Description};
}

void MibFile::WriteEmptyExcel(const std::string& savePath) {
  OpenXLSX::XLDocument doc;
  doc.create(savePath);
  auto workSheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
  workSheet.setName(ExcelLabel::Sheet_Resource);
  doc.workbook().addWorksheet(ExcelLabel::Sheet_Static);
  std::vector<std::string> headers;
  //写资源表
  GetResourceHeader(headers);
  char colPrefix = 'A';
  std::string colSuffix = "1";
  for (int col = 0, columSize = headers.size(); col < columSize; ++col) {
    workSheet.cell(colPrefix + colSuffix).value() = headers[col];
    colPrefix++;
  }
  //写静态配置表
  GetStaticHeader(headers);
  colPrefix = 'A';
  workSheet = doc.workbook().worksheet(ExcelLabel::Sheet_Static);
  for (int col = 0, columSize = headers.size(); col < columSize; ++col) {
    workSheet.cell(colPrefix + colSuffix).value() = headers[col];
    colPrefix++;
  }
  doc.saveAs(savePath);
}

void MibFile::SaveResource(
    const std::string& savePath, std::vector<MibResource>& resources,
    const std::pair<std::string, std::string>& systemResource) {
  //必须清空原来的临时文件，否则删除的设备信息还会显示
  //假设有导出文件高并发，可能会有冲突
  WriteEmptyExcel(savePath);
  OpenXLSX::XLDocument doc;
  doc.open(savePath);
  auto sheet = doc.workbook().worksheet(ExcelLabel::Sheet_Resource);
  int rowIndex = 1;
  for (int row = 0, rowSize = resources.size(); row < rowSize; ++row) {
    ++rowIndex;
    //写行
    auto res = resources[row].toVector();
    char colPrefix = 'A';
    std::string colSuffix = std::to_string(rowIndex);
    for (int col = 0, columSize = res.size(); col < columSize; ++col) {
      //写单元格
      sheet.cell(colPrefix + colSuffix).value() = res[col];
      colPrefix++;
    }
  }
  //静态资源表写死(TODO：写活
  if (doc.workbook().sheetCount() < 2)
    //可以不管表头，但是工作表必须存在
    doc.workbook().addWorksheet(ExcelLabel::Sheet_Static);
  sheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[1]);
  //信号点名称  信号点OID 值类型  测点ID  固定点值  读写权限  描述
  // A          |B|       C     D     |E|         F     G
  sheet.cell("A2").value() = "systemName";
  sheet.cell("B2").value() = systemResource.first;
  sheet.cell("C2").value() = "DisplayString";
  sheet.cell("E2").value() = systemResource.second;
  sheet.cell("F2").value() = "r";
  sheet.cell("G2").value() = "系统名称";
  doc.save();
}

bool MibFile::AppendResource(const std::string& filePath,
                             std::vector<MibResource>& resources) {
  if (!Exist(filePath)) WriteEmptyExcel(filePath);
  OpenXLSX::XLDocument doc;
  doc.open(filePath);
  auto sheet = doc.workbook().worksheet(ExcelLabel::Sheet_Resource);
  auto rowIndex = sheet.rowCount();
  for (int row = 0, n = resources.size(); row < n; ++row) {
    ++rowIndex;
    //写行
    auto res = resources[row].toVector();
    char colPrefix = 'A';
    std::string colSuffix = std::to_string(rowIndex);
    for (int col = 0, columSize = res.size(); col < columSize; ++col) {
      //写单元格
      sheet.cell(colPrefix + colSuffix).value() = res[col];
      colPrefix++;
    }
  }
  doc.save();
  return true;
}

// 0         1       3       4       5       6       9
// A         B       D       E       F       G       J
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型

//解析需要的资源：设备编码、信号点OID、测点SID，其他资源以CMDB的为准
bool MibFile::BuildResource(const std::string& filePath,
                            std::vector<IDResource>& resources) {
  if (!Exist(filePath)) return false;
  OpenXLSX::XLDocument doc;
  // try-catch防止点表在服务运行中被随意修改
  try {
    doc.open(filePath);
    auto rows = doc.workbook().worksheet(ExcelLabel::Sheet_Resource).rows();
    for (auto row = ++rows.begin(); row != rows.end(); ++row) {
      auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
      if (colValues.empty()) {
        continue;
      }
      std::string DID = colValues[1];
      std::string OID = colValues[3];
      std::string SID = colValues[5];
      DID = Trim(DID);
      OID = Trim(OID);
      SID = Trim(SID);
      if (DID == "" || OID == "") continue;  //允许SID为空（当它是一个设备时
      resources.emplace_back(IDResource(DID, OID, SID));
    }
  } catch (...) {
    return false;
  }
  return true;
}

bool MibFile::BuildMapper(
    const std::string& filePath,
    std::unordered_map<std::pair<std::string, std::string>, std::string,
                       hash_pair>& mapper) {
  if (!Exist(filePath)) return false;
  OpenXLSX::XLDocument doc;
  // try-catch防止点表在服务运行中被随意修改
  try {
    doc.open(filePath);
    auto rows = doc.workbook().worksheet(ExcelLabel::Sheet_Resource).rows();
    std::string curDID;  //当前的设备ID
    for (auto row = ++rows.begin(); row != rows.end(); ++row) {
      auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
      if (colValues.empty()) {
        continue;
      }
      std::string DID = colValues[1];
      std::string OID = colValues[3];
      std::string SID = colValues[5];
      if (DID == "" || OID == "") continue;  //允许SID为空（当它是一个设备时
      std::pair<std::string, std::string> ridDelegate = {DID, SID};
      mapper[ridDelegate] = OID;
    }
  } catch (...) {
    return false;
  }
  return true;
}

const std::unordered_map<int, std::string> kFileCodeMessage = {
    {FileCode::Valid, "校验通过"},
    {FileCode::Not_Exist, "文件不存在"},
    {FileCode::Not_File, "无法解析的文件"},
    {FileCode::Invalid_Sheet, "无效的工作表"},
    {FileCode::Invalid_Header, "无效的表头"}};

std::string MibFile::GetCodeMsg(int fileCode) {
  auto it = kFileCodeMessage.find(fileCode);
  if (it == kFileCodeMessage.end()) {
    if (fileCode)
      return fileCode > 0 ? "第" + std::to_string(fileCode) + "行校验失败"
                          : "未能理解的错误";
  }
  return it->second;
}

std::string MibFile::Trim(const std::string& str) {
  std::size_t first = 0;
  std::size_t last = str.size() - 1;
  while (first <= last && str[first] == ' ') ++first;
  while (last >= first && str[last] == ' ') --last;
  return str.substr(first, last - first + 1);
}

}  // namespace xboard
}  // namespace xbrother