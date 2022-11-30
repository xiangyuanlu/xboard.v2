#include "mib_file.h"

#include <unistd.h>

#include <regex>

#include "internal/pkg/proto/common/common.pb.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;

bool MibFile::Exist(const std::string& filePath) {
  return access(filePath.c_str(), F_OK) == 0;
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

MibFile::MibFile() : m_saving(false) {}

MibFile ::~MibFile() { m_tableUpdated.notify_all(); }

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
    // oid：空格或.开头      数字+. 重复      数字至少一次     空格结束
    auto oidRegex = std::regex("\\s*\\.?(\\d+.)*\\d+\\s*");
    //以下内容本来不允许修改，但会使用到，做一些基础格式校验
    //设备编码：-_#$,.() 数字 字母 汉字
    // auto deviceIDRegex =
    // std::regex("([-_#$,.\\(\\)\\*\\s\\w\u4e00-\u9fa5]*)+");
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
      if (!std::regex_match(OID, oidRegex)) return rowIt->rowNumber();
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

void MibFile::SaveResource(
    const std::string& path, const std::string& flag,
    const nlohmann::json& resJson, const nlohmann::json& mapper,
    const std::pair<std::string, std::string>& systemResource) {
  m_saving = true;

  OpenXLSX::XLDocument doc;
  GetEmptyExcel(doc, path);

  auto sheet = doc.workbook().worksheet(ExcelLabel::Sheet_Resource);
  int rowIndex = 1;
  // 0         1       3       4       5       6       9       10
  // A         B       D       E       F       G       J       K
  //设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数

  ProgressMsg msg;
  msg.set_status(1);
  msg.set_id(flag);
  std::shared_ptr<CBlockQueue<ProgressMsg>> msgQueue;
  MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, msgQueue);

  //导出资源表时,所有资源一定已经被加载并记录了映射表,如果没有就忽略
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    //如果有该设备类型,至少有一组测点和一个设备
    auto& resourceGroup = resJson[i];

    std::string deviceType = resourceGroup[0]["device_type"];
    nlohmann::json deviceMapper;
    if (mapper.find(deviceType) == mapper.end()) continue;
    deviceMapper = mapper[deviceType];

    int j = 1, count = resourceGroup.size();
    // xi*yi,用来确定当前加载的设备在总量的位置
    int span = groupSize * (count - 1);
    msg.set_total(4 * span);

    for (; j < count; j++) {
      //解析oid
      auto& deviceBaseInfo = resourceGroup[j];
      std::string device_id = deviceBaseInfo["device_id"];
      if (deviceMapper.find(device_id) == deviceMapper.end()) continue;
      std::string oid = deviceMapper[device_id];

      //提取设备信息
      MibResource deviceResource;
      auto& deviceAttrInfo = deviceBaseInfo["attributes"];
      deviceResource.resourceID = deviceBaseInfo["resource_id"];
      deviceResource.OID = oid;
      deviceResource.ridDelegate.first = device_id;
      deviceResource.deviceName = deviceResource.spotName =
          deviceAttrInfo["name"];
      deviceResource.deviceType = deviceType;

      {
        msg.set_current(span + i * (count - 1) + j);
        char buffer[50];
        sprintf(buffer, "加载类型%s %d/%d", deviceType.c_str(), j, count - 1);
        msg.set_msg(buffer);
        msgQueue->Push(msg);
      }

      std::string transfer = deviceAttrInfo["transfer"];

      {
        if (transfer[9] == 'C') {
          // transfer=ComTransfer;com=/dev/ttyS1时，替换为transfer=ComTransfer;com=Com1
          std::string baseTrans = "transfer=ComTransfer;com=Com";
          transfer = transfer[35] == ';'
                         ? baseTrans + transfer[34]
                         : baseTrans + transfer[34] + transfer[35];

        } else {
          //提取需要的transfer参数(至多查找三次';')
          size_t pEnd, pLen;
          int pTagTime = 0;
          for (pEnd = 18, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
            if (transfer[pEnd] == ';') {
              pTagTime++;
              if (pTagTime > 2) break;
            }
          }
          transfer = transfer.substr(0, pEnd);
        }
      }

      deviceResource.transferParams = transfer;

      {
        rowIndex++;
        sheet.row(rowIndex).values() = {
            deviceResource.deviceName,    deviceResource.ridDelegate.first,
            deviceResource.spotName,      deviceResource.OID,
            deviceResource.valueType,     deviceResource.ridDelegate.second,
            deviceResource.access,        deviceResource._unit,
            deviceResource.valueEnum,     deviceResource.deviceType,
            deviceResource.transferParams};
      }

      //解析该设备的一组测点
      auto& spotArrayJson = resourceGroup[0]["data"];
      for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
        //基本信息与设备相同
        MibResource spotResource = deviceResource;
        auto& spotInfo = spotArrayJson[si];
        std::string mapID = spotInfo["map_ids"];
        spotResource.resourceID = deviceResource.resourceID + '_' + mapID;
        spotResource.OID = OidNode::GetOIDFromExist(oid, mapID);

        spotResource.spotName = spotInfo["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = spotInfo["value_type"];
        spotResource.valueType =
            value_type[0] == 'i' ? "INTEGER" : "DisplayString";
        spotResource.ridDelegate.second = mapID;
        spotResource.access = spotInfo["access"];
        spotResource._unit = spotInfo["unit"];
        spotResource.valueEnum = spotInfo["mapper"];

        {
          rowIndex++;
          sheet.row(rowIndex).values() = {
              spotResource.deviceName,    spotResource.ridDelegate.first,
              spotResource.spotName,      spotResource.OID,
              spotResource.valueType,     spotResource.ridDelegate.second,
              spotResource.access,        spotResource._unit,
              spotResource.valueEnum,     spotResource.deviceType,
              spotResource.transferParams};
        }
      }
    }
  }

  {
    msg.set_total(4);
    msg.set_current(3);
    msg.set_msg("解析系统静态资源");
    msgQueue->Push(msg);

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
  }

  {
    msg.set_total(8);
    msg.set_current(7);
    msg.set_msg("正在保存资源");
    msgQueue->Push(msg);
  }

  doc.save();
  doc.close();
  m_saving = false;
  m_tableUpdated.notify_all();
}

// 0         1       3       4       5       6       9
// A         B       D       E       F       G       J
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型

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
      //简单除去多余空格和.  所有OID都只用xxx.xxx.xxx格式
      OID = Trim(OID);
      mapper[ridDelegate] = OID.front() == '.' ? OID.substr(1) : OID;
    }
  } catch (...) {
    return false;
  }
  return true;
}

void MibFile::WaitSaving() {
  std::unique_lock<std::mutex> lock(m_mtxSaved);
  m_tableUpdated.wait(lock);
}

void MibFile::GetEmptyExcel(OpenXLSX::XLDocument& doc,
                            const std::string& path) {
  doc.create(path);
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
}

}  // namespace xboard
}  // namespace xbrother