#include "modbus_file.h"

#include <unistd.h>

#include <regex>

#include "internal/pkg/proto/common/common.pb.h"
#include "modbus_center.h"
#include "pkg/util/log/log.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/strings/x_replace.h"
#include "xlsxwriter.h"

namespace xbrother {
namespace xboard {

using namespace util;
using internal::pkg::proto::common::ProgressMsg;

bool ModbusFile::Exist(const std::string& filePath) {
  return access(filePath.c_str(), F_OK) == 0;
}

// 0         1       3       4       5       6          9       10
// A         B       D       E       F       G          J       K
//设备名称  设备编码  信号点名称 功能码  寄存器号  寄存器别名  值类型  测点序号
//设备类型  通信参数
// TODO:校验后去除前后空格、校验静态点表
bool ModbusFile::Valid(const std::string& oriFilePath, std::string& resMsg,
                       bool deepCheck) {
  if (!Exist(oriFilePath)) {
    Error("modbus temp file: {} not found", oriFilePath);
    resMsg = "文件不存在";
    return false;
  }
  //用于在崩溃前定位错误位置
  int currentSheet = 1, currentRow = 1;
  try {
    OpenXLSX::XLDocument doc;
    doc.open(oriFilePath);
    if (doc.workbook().sheetCount() < 1) {
      resMsg = "无效的工作表";
      return false;
    }
    //************************校验REG与测点ID表
    auto worksheet =
        doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
    //************校验表头
    auto rowHeader = worksheet.row(1);
    auto colValues = std::vector<OpenXLSX::XLCellValue>(rowHeader.values());
    if (colValues.empty()) {
      resMsg = "表头缺失";
      return false;
    }
    std::vector<std::string> headers;
    GetResourceHeader(headers);
    for (int i = 0, n = headers.size(); i < n; ++i) {
      if (headers[i] != (std::string)colValues[i]) {
        resMsg = "无效的表头";
        return false;
      }
    }
    if (!deepCheck) return true;
    //************校验表格内容
    auto rows = worksheet.rows();
    // reg：modbus 寄存器地址校验
    auto regRegex = std::regex("^4\\d{4}$");
    //以下内容本来不允许修改，但会使用到，做一些基础格式校验
    //设备编码：-_#$,.() 数字 字母 汉字
    // auto deviceIDRegex =
    // std::regex("([-_#$,.\\(\\)\\*\\s\\w\u4e00-\u9fa5]*)+");
    // sid：数字
    auto sidRegex = std::regex("\\d+");
    // 读写权限：r w rw
    // auto accessRegex = std::regex("r|w|rw");
    //值类型暂不做校验，错误类型一律视为DisplayString
    for (auto rowIt = ++rows.begin(); r.owIt != rows.end(); ++rowIt) {
      currentRow++;
      colValues = std::vector<OpenXLSX::XLCellValue>(rowIt->values());
      //只允许出现整行空行
      if (colValues.empty()) continue;
      std::string deviceID = colValues[1];
      std::string REG = colValues[4];
      //设备的sid为空
      std::string SID = colValues[7];
      if (REG.empty())
        resMsg = "REG为空";
      else if (deviceID.empty())
        resMsg = "设备编码为空";
      else if (SID.empty())
        resMsg = "测点序号为空";
      else if (!std::regex_match(REG, regRegex))
        resMsg = "REG校验失败";
      else if (!std::regex_match(SID, sidRegex))
        resMsg = "测点序号校验失败";
      if (!resMsg.empty()) {
        resMsg = std::string(ExcelLabel::Sheet_Resource) + "第" +
                 std::to_string(rowIt->rowNumber()) + "行" + resMsg;
        return false;
      }
    }
  }
  return true;
}

void ModbusFile::GetResourceHeader(std::vector<std::string>& headers) {
  headers = {ExcelLabel::Label_Device_Name_Read,
             ExcelLabel::Label_Device_ID_Read,
             ExcelLabel::Label_Spot_Name_Read,
             ExcelLabel::Label_Spot_FUNCODE,
             ExcelLabel::Label_Spot_REG,
             ExcelLabel::Label_Spot_REG_ALIA,
             ExcelLabel::Label_Value_Type_Read,
             ExcelLabel::Label_Spot_ID_Read,
             ExcelLabel::Label_Access_Read,
             ExcelLabel::Label_Unit_Read,
             ExcelLabel::Label_Value_Enum_Read,
             ExcelLabel::Label_Device_Type_Read,
             ExcelLabel::Label_Transfer_Params_Read};
}

void ModbusFile::GetEmptyExcel(OpenXLSX::XLDocument& doc,
                               const std::string& path) {
  doc.create(path);
  auto workSheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
  workSheet.setName(ExcelLabel::Sheet_Resource);
  std::vector<std::string> headers;
  //写资源表
  GetResourceHeader(headers);
  char colPrefix = 'A';
  std::string colSuffix = "1";
  for (int col = 0, columSize = headers.size(); col < columSize; ++col) {
    workSheet.cell(colPrefix + colSuffix).value() = headers[col];
    colPrefix++;
  }
}

//保存资源表(allowed:允许继续进行)
void ModbusFile::SaveResource(const std::string& targetPath,
                              const std::string& mapperPath,
                              const std::atomic<bool>& allowed,
                              const nlohmann::json& resJson) {
  lxw_workbook* workbook = workbook_new(targetPath.c_str());
  lxw_worksheet* worksheet =
      workbook_add_worksheet(workbook, ExcelLabel::Sheet_Resource);
  int rowIndex = 0;
  // 0         1       3       4       5       6       9       10
  // A         B       D       E       F       G       J       K
  //设备名称  设备编码  信号点REG 值类型  测点SID 读写权限  设备类型 通信参数
  //创建资源表表头
  worksheet_write_string(worksheet, rowIndex, 0,
                         ExcelLabel::Label_Device_Name_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 1,
                         ExcelLabel::Label_Device_ID_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 2,
                         ExcelLabel::Label_Spot_Name_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 3, ExcelLabel::Label_Spot_FUNCODE,
                         NULL);
  worksheet_write_string(worksheet, rowIndex, 4, ExcelLabel::Label_Spot_REG,
                         NULL);
  worksheet_write_string(worksheet, rowIndex, 5,
                         ExcelLabel::Label_Spot_REG_ALIA, NULL);
  worksheet_write_string(worksheet, rowIndex, 6,
                         ExcelLabel::Label_Value_Type_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 7, ExcelLabel::Label_Spot_ID_Read,
                         NULL);
  worksheet_write_string(worksheet, rowIndex, 8, ExcelLabel::Label_Access_Read,
                         NULL);
  worksheet_write_string(worksheet, rowIndex, 9, ExcelLabel::Label_Unit_Read,
                         NULL);
  worksheet_write_string(worksheet, rowIndex, 10,
                         ExcelLabel::Label_Value_Enum_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 11,
                         ExcelLabel::Label_Device_Type_Read, NULL);
  worksheet_write_string(worksheet, rowIndex, 12,
                         ExcelLabel::Label_Transfer_Params_Read, NULL);

  std::shared_ptr<CBlockQueue<ProgressMsg>> msgQueue;
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(MODBUS_EXPORT,
                                                       msgQueue)) {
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
    int span = groupSize * count;
    msg.set_total(4 * span);

    for (; j < count; j++) {
      //每加载一次设备检查是否允许继续（是否被中断
      // TODO:优化可能造成更慢的导出速度
      if (!allowed) {
        Error("the modbus export table action was interrupted!");
        msg.set_current(1);
        msg.set_total(1);
        msg.set_status(MsgStatus::Disabled);
        msg.set_msg("已中断！");
        msgQueue->Push(msg);
        return;
      }
      {
        msg.set_current(span + i * count + j + 1);
        char buffer[128];
        sprintf(buffer, "加载类型%s %d/%d\n请勿关闭", deviceType.c_str(), j + 1,
                count);
        msg.set_msg(buffer);
        msgQueue->Push(msg);
      }
      //查找映射表，解析oid
      const nlohmann::json& deviceBaseInfo = devicesArray[j];
      std::string device_id = deviceBaseInfo["device_id"];
      std::string REG;
      if (deviceMapper.find(device_id) != deviceMapper.end()) {
        REG = deviceMapper[device_id];
      } else {
        // deviceIndex++;
        // TODO
        // REG = OidNode::GetOIDFromDefault(deviceType, "0", deviceIndex);
        // deviceMapper[device_id] = REG;
        // addDeviceFlag = true;
      }

      std::string resourceID = deviceBaseInfo["resource_id"];
      auto& deviceAttrInfo = deviceBaseInfo["attributes"];
      std::string deviceName = deviceAttrInfo["name"];
      std::string spotName = deviceName + ":采集状态";
      std::string funCode = "";
      std::string regAlia = "";
      std::string transfer = deviceAttrInfo["transfer"];
      //默认值
      std::string valueType = "INTEGER";
      std::string spotID = "0";
      std::string access = "r";
      std::string _unit = "";
      std::string valueEnum = "0=异常;1=正常";
      //将com=/dev/ttyS1替换为com=COM1
      std::size_t devParamPos = transfer.find("/dev/ttyS", 20);
      if (devParamPos != std::string::npos) {
        transfer.replace(devParamPos, 9, "COM");
      }
      //记录行
      rowIndex++;
      worksheet_write_string(worksheet, rowIndex, 0, deviceName.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 1, device_id.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 2, spotName.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 3, funCode.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 4, REG.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 5, regAlia.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 6, valueType.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 7, spotID.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 8, access.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 9, _unit.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 10, valueEnum.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 11, deviceType.c_str(), NULL);
      worksheet_write_string(worksheet, rowIndex, 12, transfer.c_str(), NULL);

      //解析该设备的一组测点
      for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
        const nlohmann::json& spotInfo = spotsArray[si];
        spotID = spotInfo["id"];
        // TODO
        std::string spotFunCode;
        std::string spotReg;
        std::string spotRegAlia;
        // std::string spotREG = OidNode::GetOIDFromExist(REG, spotID);
        spotName = spotInfo["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = spotInfo["value_type"];
        valueType = value_type[0] == 'i' ? "INTEGER" : "DisplayString";

        access = spotInfo["access"];
        _unit = spotInfo["unit"];
        valueEnum = spotInfo["mapper"];
        //记录行
        rowIndex++;
        worksheet_write_string(worksheet, rowIndex, 0, deviceName.c_str(),
                               NULL);
        worksheet_write_string(worksheet, rowIndex, 1, device_id.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 2, spotName.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 3, spotFunCode.c_str(),
                               NULL);
        worksheet_write_string(worksheet, rowIndex, 3, spotReg.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 3, spotRegAlia.c_str(),
                               NULL);
        worksheet_write_string(worksheet, rowIndex, 4, valueType.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 5, spotID.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 6, access.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 7, _unit.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 8, valueEnum.c_str(), NULL);
        worksheet_write_string(worksheet, rowIndex, 9, deviceType.c_str(),
                               NULL);
        worksheet_write_string(worksheet, rowIndex, 10, transfer.c_str(), NULL);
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
    msg.set_total(8);
    msg.set_current(7);
    msg.set_msg("正在保存资源\n请勿关闭");
    msgQueue->Push(msg);
  }
  workbook_close(workbook);
}

// 0         1       3       4       5       6       9
// A         B       D       E       F       G       J
//设备名称  设备编码  信号点REG 值类型  测点SID 读写权限  设备类型

DelegateRID2REGMap ModbusFile::GetDIYMapper(const std::string& filePath) {
  DelegateRID2REGMap mapper;
  if (!Exist(filePath)) return mapper;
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
      std::string DID = colValues[ExcelLabel::ColNum::DeviceID];
      std::string REG = colValues[ExcelLabel::ColNum::SpotRegAddr];
      std::string SID = colValues[ExcelLabel::ColNum::SpotID];
      std::string FCODE = colValues[ExcelLabel::ColNum::SpotFunCode];
      if (DID.empty() || REG.empty() || SID.empty() || FCODE.empty()) {
        Error(
            "Diy mapper lack of deviceID or reg or spotID or funcCode, in {} "
            "row",
            rows);
        continue;
      }
      std::pair<std::string, std::string> ridDelegate = {DID, SID};
      //简单除去多余空格和.  所有REG都只用xxx.xxx.xxx格式
      REG = Trim(REG);
      mapper[ridDelegate] = {REG, FCODE};
    }
  } catch (const std::exception& e) {
    Error("snmp get diy mapper from {} error: {}", filePath, e.what());
    mapper.clear();
  }
  return mapper;
}

nlohmann::json ModbusFile::GetDefaultMapper(const std::string& filePath) {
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

void ModbusFile::SaveMapper(const std::string& filePath,
                            const nlohmann::json& mapper) {
  auto res = mapper.dump();
  std::ofstream ofStream(filePath);
  ofStream.write(res.c_str(), res.size());
  ofStream.close();
}

std::string ModbusFile::Trim(const std::string& str) {
  std::size_t first = 0;
  std::size_t last = str.size() - 1;
  while (first <= last && str[first] == ' ') ++first;
  while (last >= first && str[last] == ' ') --last;
  return str.substr(first, last - first + 1);
}

}  // namespace xboard
}  // namespace xbrother