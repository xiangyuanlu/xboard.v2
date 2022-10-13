#include "mib_file.h"

#include <OpenXLSX.hpp>
#include <regex>
namespace xbrother {
namespace xboard {

// 0         1       3       4       5       6       9       10
// A         B       D       E       F       G       J       K
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数
bool MibFile::Valid(const std::string& filePath) {
  OpenXLSX::XLDocument doc;
  doc.open(filePath);
  auto resourceSheet =
      doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
  //************校验表头
  auto row = resourceSheet.row(1);
  auto colValues = std::vector<OpenXLSX::XLCellValue>(row.values());
  if (colValues.empty()) return false;
  std::vector<std::string> headers;
  GetResourceHeader(headers);
  for (int i = 0, n = headers.size(); i < n; ++i) {
    if (headers[i] != (std::string)colValues[i]) {
      return false;
    }
  }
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
  auto accessRegex = std::regex("r|w|rw");
  //值类型暂不做校验，错误类型一律视为DisplayString
  for (auto rowIt = ++rows.begin(); rowIt != rows.end(); ++rowIt) {
    colValues = std::vector<OpenXLSX::XLCellValue>(rowIt->values());
    //只允许出现整行空行
    if (colValues.empty()) continue;
    //设备编码
    std::string OID = colValues[3];
    std::string deviceID = colValues[1];
    std::string valueAccess = colValues[6];
    if (OID.empty() || deviceID.empty() || valueAccess.empty()) return false;
    if (!std::regex_match(OID, oidRegex) ||
        !std::regex_match(deviceID, deviceIDRegex) ||
        !std::regex_match(valueAccess, accessRegex))
      return false;

    std::string SID = colValues[5];
    if (!SID.empty() && !std::regex_match(SID, sidRegex)) return false;
  }
  return true;
}

void MibFile::GetResourceHeader(std::vector<std::string>& headers) {
  headers = {TableLabel::Label_Device_Name,    TableLabel::Label_Device_ID,
             TableLabel::Label_Spot_Name,      TableLabel::Label_Spot_OID,
             TableLabel::Label_Value_Type,     TableLabel::Label_Spot_ID,
             TableLabel::Label_Access,         TableLabel::Label_Unit,
             TableLabel::Label_Value_Enum,     TableLabel::Label_Device_Type,
             TableLabel::Label_Transfer_Params};
}

}  // namespace xboard
}  // namespace xbrother