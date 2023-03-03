#include "mib_file.h"

#include <malloc.h>
#include <unistd.h>

#include <regex>

#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/util/log/log.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/strings/x_replace.h"
#include "snmp_center.h"

namespace xbrother {
namespace xboard {

using namespace util;
using internal::pkg::proto::common::ProgressMsg;
using defer = std::shared_ptr<void>;

bool MibFile::Exist(const std::string& filePath) {
  return access(filePath.c_str(), F_OK) == 0;
}

// 0         1       3       4       5       6       9       10
// A         B       D       E       F       G       J       K
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数
// TODO:校验后去除前后空格
int MibFile::Valid(const std::string& oriFilePath, bool deepCheck) {
  if (!Exist(oriFilePath)) return FileCode::Not_Exist;
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  try {
    OpenXLSX::XLDocument doc;
    doc.open(oriFilePath);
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
    }

  } catch (const std::exception& e) {
    //文件格式或者内容问题，很有可能导致崩溃
    Error("snmp check file: {} error: {}", oriFilePath, e.what());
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

//保存资源表(allowed:允许继续进行)
void MibFile::SaveResource(
    const std::string& targetPath, const std::string& mapperPath,
    const std::atomic<bool>& allowed, const nlohmann::json& resJson,
    const std::shared_ptr<StaticValueMap>& systemResource) {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  OpenXLSX::XLDocument doc;
  GetEmptyExcel(doc, targetPath);

  auto sheet = doc.workbook().worksheet(ExcelLabel::Sheet_Resource);
  int rowIndex = 1;
  // 0         1       3       4       5       6       9       10
  // A         B       D       E       F       G       J       K
  //设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数

  std::shared_ptr<CBlockQueue<ProgressMsg>> msgQueue;
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(SNMP_EXPORT, msgQueue)) {
    //不存在队列ID，一般不会出现
    Error("unrecognizable update flag when get msg queue!");
    return;
  }
  ProgressMsg msg;
  msg.set_status(MsgStatus::Loading);

  auto mapper = GetDefaultMapper(mapperPath);
  //需要添加mapper
  bool updateMapper = false;

  //进度1/4-1/2
  //为满足导出默认点表时总是导出全量资源，映射表中可能尚未记录新增设备信息
  for (int i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    //如果有该设备类型,至少有一组测点和一个设备
    const nlohmann::json& resourceGroup = resJson[i];
    const nlohmann::json& devicesArray = resourceGroup["devices"];
    const nlohmann::json& spotsArray = resourceGroup["spots"];

    std::string deviceType = resourceGroup["device_type"];
    nlohmann::json deviceMapper;
    //需要添加mapper
    bool addDeviceFlag = false;
    int deviceIndex;
    if (mapper.find(deviceType) != mapper.end()) {
      deviceMapper = mapper[deviceType];
      deviceIndex = deviceMapper.size();
    } else {
      deviceIndex = 0;
    }

    int j = 0, count = resourceGroup["device_count"];
    // xi*yi,用来确定当前加载的设备在总量的位置
    int span = groupSize * (count - 1);
    msg.set_total(4 * span);

    for (; j < count; j++) {
      //每加载一次设备检查是否允许继续（是否被中断
      // TODO:优化可能造成更慢的导出速度
      if (!allowed) {
        Error("the snmp export table action was interrupted!");
        msg.set_current(1);
        msg.set_total(1);
        msg.set_status(MsgStatus::Disabled);
        msg.set_msg("已中断！");
        msgQueue->Push(msg);
        return;
      }
      {
        msg.set_current(span + i * (count - 1) + j + 1);
        char buffer[128];
        sprintf(buffer, "加载类型%s %d/%d\n请勿关闭", deviceType.c_str(), j,
                count - 1);
        msg.set_msg(buffer);
        msgQueue->Push(msg);
      }
      //查找映射表，解析oid
      const nlohmann::json& deviceBaseInfo = devicesArray[j];
      std::string device_id = deviceBaseInfo["device_id"];
      std::string OID;
      if (deviceMapper.find(device_id) != deviceMapper.end()) {
        OID = deviceMapper[device_id];
      } else {
        deviceIndex++;
        OID = OidNode::GetOIDFromDefault(deviceType, "0", deviceIndex);
        deviceMapper[device_id] = OID;
        addDeviceFlag = true;
      }

      std::string resourceID = deviceBaseInfo["resource_id"];
      auto& deviceAttrInfo = deviceBaseInfo["attributes"];
      std::string deviceName = deviceAttrInfo["name"];
      std::string transfer = deviceAttrInfo["transfer"];
      //默认值
      std::string valueType = "DisplayString";
      std::string spotID = "";
      std::string access = "r";
      std::string _unit = "";
      std::string valueEnum = "";
      //提取transfer参数
      {
        // transfer=ComTransfer;com=/dev/ttyS1时，替换为transfer=ComTransfer;com=COM1
        std::size_t devParamPos = transfer.find("/dev/ttyS", 20);
        if (devParamPos != std::string::npos) {
          transfer.replace(devParamPos, 9, "COM");
        }
      }
      //记录行
      {
        rowIndex++;
        sheet.row(rowIndex).values() = {
            deviceName, device_id, deviceName, OID,        valueType, spotID,
            access,     _unit,     valueEnum,  deviceType, transfer};
      }

      //解析该设备的一组测点
      for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
        const nlohmann::json& spotInfo = spotsArray[si];
        spotID = spotInfo["map_ids"];
        std::string spotOID = OidNode::GetOIDFromExist(OID, spotID);
        std::string spotName = spotInfo["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = spotInfo["value_type"];
        valueType = value_type[0] == 'i' ? "INTEGER" : "DisplayString";

        access = spotInfo["access"];
        _unit = spotInfo["unit"];
        valueEnum = spotInfo["mapper"];
        //记录行
        {
          rowIndex++;
          sheet.row(rowIndex).values() = {
              deviceName, device_id, spotName,  spotOID,    valueType, spotID,
              access,     _unit,     valueEnum, deviceType, transfer};
        }
      }
    }
    //该类型的资源解析结束,检查是否需要更新映射表
    if (addDeviceFlag) {
      mapper[deviceType] = deviceMapper;
      updateMapper = true;
    }
  }

  if (updateMapper) {
    msg.set_total(8);
    msg.set_current(5);
    msg.set_msg("保存映射关系\n请勿关闭");
    msgQueue->Push(msg);

    SaveMapper(mapperPath, mapper);
  }

  {
    msg.set_total(4);
    msg.set_current(3);
    msg.set_msg("解析系统静态资源\n请勿关闭");
    msgQueue->Push(msg);

    //静态资源表
    if (doc.workbook().sheetCount() < 2)
      //可以不管表头，但是工作表必须存在
      doc.workbook().addWorksheet(ExcelLabel::Sheet_Static);
    sheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[1]);
    int rowIndex = 2;
    //信号点名称  信号点OID 值类型  测点ID  固定点值  读写权限  描述
    // A          |B|       C     D     |E|         F     G
    for (const auto& staticValue : systemResource->Content()) {
      sheet.row(rowIndex).values() = {staticValue.first,
                                      staticValue.second.OID,
                                      "DisplayString",
                                      "",
                                      staticValue.second.value,
                                      "r",
                                      staticValue.second.description};
      rowIndex++;
    }
  }

  {
    msg.set_total(8);
    msg.set_current(7);
    msg.set_msg("正在保存资源\n请勿关闭");
    msgQueue->Push(msg);
  }

  doc.save();
  doc.close();
}

// 0         1       3       4       5       6       9
// A         B       D       E       F       G       J
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型

DelegateRID2OIDMap MibFile::GetDIYMapper(const std::string& filePath) {
  DelegateRID2OIDMap mapper;
  if (!Exist(filePath)) return mapper;
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  // try-catch防止点表在服务运行中被随意修改
  try {
    OpenXLSX::XLDocument doc;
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
    //静态资源直接覆盖
    rows = doc.workbook().worksheet(ExcelLabel::Sheet_Static).rows();
    auto& staticMap = SnmpCenter::GetInstance().GetStaticValueMap();
    for (auto row = ++rows.begin(); row != rows.end(); ++row) {
      auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
      if (colValues.empty()) {
        continue;
      }
      //信号点名称、信号点OID、值类型、测点ID、固定点值、读写权限、描述
      std::string spotName = colValues[0];
      std::string OID = colValues[1];
      spotName = Trim(spotName);
      OID = Trim(OID);
      if (spotName.empty() || OID.empty()) continue;
      StaticMibValue sMibValue;
      sMibValue.OID = OID;
      sMibValue.value = (std::string)colValues[4];
      sMibValue.description = (std::string)colValues[6];
      staticMap->SetValue(spotName, sMibValue);
    }

  } catch (const std::exception& e) {
    Error("snmp get diy mapper from {} error: {}", filePath, e.what());
    mapper.clear();
  }
  return mapper;
}

nlohmann::json MibFile::GetDefaultMapper(const std::string& filePath) {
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

void MibFile::SaveMapper(const std::string& filePath,
                         const nlohmann::json& mapper) {
  auto res = mapper.dump();
  std::ofstream ofStream(filePath);
  ofStream.write(res.c_str(), res.size());
  ofStream.close();
}

std::string MibFile::GetCodeMsg(int fileCode) {
  const std::unordered_map<int, std::string> kFileCodeMessage = {
      {FileCode::Valid, "校验通过"},
      {FileCode::Not_Exist, "文件不存在"},
      {FileCode::Not_File, "无法解析的文件"},
      {FileCode::Invalid_Sheet, "无效的工作表"},
      {FileCode::Invalid_Header, "无效的表头"}};
  // fileCode大于0时，为具体的行错误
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