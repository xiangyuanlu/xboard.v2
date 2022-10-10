#include "mib_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <iostream>

#include "pkg/util/log/log.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
namespace xbrother {
namespace xboard {

MibManager::MibManager() { defaultOID = true; }

// TODO:将初始化R-O-V分离
bool MibManager::Init() {
  SharedResourceManager::GetInstance().Attach(GetInstance());
  // 默认OID规则时需要从点表先初始化
  return ParseResource();
}
//更新北向配置时调用
bool MibManager::UpdateRule(bool defaultRule) {
  defaultOID = defaultRule;
  return Update();
}
//主动更新资源,同步更新
bool MibManager::Update() {
  //自定义OID固定读点表，默认OID读CMDB，如果资源被清空，需要先读点表
  bool ret = true;
  if (defaultOID) {
    if (Empty()) {
      ret = ParseResource();
      if (!ret) return ret;
    }
    //完全信任从cmdb更新的资源
    SharedResourceManager::GetInstance().UpdateResource(false);
  } else {
    ret = ParseResource();
  }
  return ret;
}

//应该避免频繁地加载、释放资源
void MibManager::FreeResource() {
  deviceIndexMap.clear();
  m_ridOid.clear();
  m_oidValueSnap.clear();
  m_writeOidRid.clear();
}

// cmdb中resource有更新
void MibManager::OnUpdate(const std::string& str) {
  if (defaultOID) {
    auto resVector = BuildResource(str);
    if (ParseResource(resVector)) {
      SaveResource(resVector);
    }
  }
}

//查找m_ridOid,有该测点才更新
void MibManager::ProcessSpotValue(
    std::shared_ptr<std::vector<SpotValue>> spotValues) {
  for (int i = 0, n = spotValues->size(); i < n; ++i) {
    auto& spotValue = spotValues->at(i);
    if (m_ridOid.find(spotValue.resource_id) != m_ridOid.end()) {
      auto& OID = m_ridOid[spotValue.resource_id];
      m_oidValueSnap[OID].value = spotValue.value;
      m_oidValueSnap[OID].status = spotValue.status;
    }
  }
}

bool MibManager::ExistOID(const std::string& oid) {
  return m_oidValueSnap.find(oid) != m_oidValueSnap.end();
}

std::string MibManager::GetWriteRID(const std::string& oid) {
  return m_writeOidRid.find(oid) == m_writeOidRid.end()
             ? mibArguments.unknownRid
             : m_writeOidRid[oid];
}

std::string MibManager::GetNextOID(const std::string& oid) {
  auto it = m_oidValueSnap.find(oid);
  if (it != m_oidValueSnap.end() && (++it) != m_oidValueSnap.end()) {
    return it->first;
  }
  //不存在的oid next也应该指向第一个oid
  return m_oidValueSnap.begin()->first;
}

//获取oid对应的value,需要在调用处保证存在oid
std::variant<int, const char*> MibManager::GetValue(const std::string& oid) {
  if (m_oidValueSnap[oid].status == XbrotherStatus::CommunicationError) {
    return mibArguments.disconnectValue;
  } else if (m_oidValueSnap[oid].status != XbrotherStatus::Normal) {
    return mibArguments.unknownErrorValue;
  }
  auto _type = m_oidValueSnap[oid].valueType;
  if (SnmpValueType::DisplayString == _type) {
    return m_oidValueSnap[oid].value.c_str();
  }
  return std::stoi(m_oidValueSnap[oid].value);
}

//从cmdb获取resource,格式/r/n{}/r/n{}，不生成OID，需要经过解析
std::vector<MibResource> MibManager::BuildResource(const std::string& str) {
  // PS：返回的resource以RID排序，一个设备后面跟着他的测点
  std::size_t beg = 2;
  std::size_t end = 2;
  std::vector<MibResource> resVector;
  while (true) {
    end = str.find_first_of("\r\n", beg);
    std::string token;
    if (end != std::string::npos) {
      token = str.substr(beg, end - beg);
      beg = end + 2;
    } else {
      //解析到最后一个resource，找不到下一个/r/n
      token = str.substr(beg);
    }
    MibResource resource;
    //解析token，即一个resource的json
    try {
      rapidjson::Document tokenJson;
      tokenJson.Parse(token.c_str());
      // parentID = tokenJson["parent_id"].GetString();
      // attributes字段是一个json的字符串
      rapidjson::Document attrJson;
      attrJson.Parse(tokenJson["attributes"].GetString());
      if (attrJson.HasMember("device_type")) {
        //是一个设备
        resource.deviceName = resource.spotName = attrJson["name"].GetString();
        resource.deviceID = tokenJson["resource_id"].GetString();
        resource.deviceType = attrJson["device_type"].GetString();
        resource.transferParams = attrJson["transfer"].GetString();
      } else {
        //否则是一个测点，从父节点查找设备信息,并且父节点设备一定在尾部
        resource = resVector[resVector.size() - 1];
        resource.spotName = attrJson["name"].GetString();
        //只有int系列类型被视为INTEGER，其余为DisplayString
        resource.valueType = attrJson["value_type"].GetString()[0] == 'i'
                                 ? "INTEGER"
                                 : "DisplayString";
        resource.spotID = attrJson["map_ids"].GetString();
        resource.access = attrJson["access"].GetString();
        resource._unit = attrJson["unit"].GetString();
        resource.valueEnum = attrJson["mapper"].GetString();
      }
    } catch (const std::exception& e) {
      Error("parse resource from cmdb error:{}", e.what());
      continue;
    };
    resVector.emplace_back(resource);
    if (beg < end) break;
  }
  return resVector;
}

//保存resource到默认点表,TODO：清除原来的数据
void MibManager::SaveResource(std::vector<MibResource>& resVector) {
  OpenXLSX::XLDocument doc;
  doc.open(GetTableFilePath());
  //第一张表格
  auto sheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
  for (int row = 0, rowSize = resVector.size(); row < rowSize; ++row) {
    //写行
    auto res = resVector[row].toVector();
    char colPrefix = 'A';
    std::string colSuffix = std::to_string(row + 2);
    for (int col = 0, valSize = res.size(); col < valSize; ++col) {
      //写单元格
      sheet.cell(colPrefix + colSuffix).value() = res[col];
      colPrefix++;
    }
  }
  doc.save();
}

//从cmdb解析resource
bool MibManager::ParseResource(std::vector<MibResource>& resVector) {
  //保留原来的R-O映射
  auto ro_snap = m_ridOid;
  m_ridOid.clear();
  m_oidValueSnap.clear();
  m_writeOidRid.clear();
  for (int i = 0, n = resVector.size(); i < n; i++) {
    //解析一个resource
    auto& mibResource = resVector[i];
    bool isDevice = mibResource.spotName == mibResource.deviceName;
    std::string RID;
    MibValue mibValue(mibResource.valueType, mibResource.access);
    //解析RID和初始value
    if (isDevice) {
      RID = mibResource.deviceID;
      mibValue.status = XbrotherStatus::Normal;
      mibValue.value = mibResource.deviceName;
    } else {
      RID = mibResource.deviceID + '_' + mibResource.spotID;
      mibValue.value = mibResource.access == "w"
                           ? mibArguments.unknownErrorValue  //只写测点
                           : mibArguments.defaultValue;      //可读测点
    }
    //解析OID
    if (ro_snap.find(RID) != ro_snap.end()) {
      mibResource.OID = ro_snap[RID];
    } else {
      int index;
      // index等于该类设备index+1
      if (isDevice) {
        if (deviceIndexMap.find(mibResource.deviceName) ==
            deviceIndexMap.end()) {
          index = deviceIndexMap[mibResource.deviceName] = 1;
        } else {
          index = ++deviceIndexMap[mibResource.deviceName];
        }
        mibResource.OID = OidNode(mibResource.deviceType, index).getOID();
      } else {
        index = deviceIndexMap[mibResource.deviceName];
        std::string SID = ConvertIDStyle(mibResource.spotID, '.');
        mibResource.OID = OidNode(mibResource.deviceType, index, SID).getOID();
      }
    }
    m_ridOid[RID] = mibResource.OID;
    if (mibValue.valueAccess != ValueAccess::VRead) {
      //可写测点
      m_writeOidRid[mibResource.OID] = RID;
    }
    m_oidValueSnap[mibResource.OID] = mibValue;
  }
  return true;
}

//从点表解析resource
// 0         1       3       4       5       6       9       10
// A         B       D       E       F       G       J       K
//设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数
bool MibManager::ParseResource() {
  OpenXLSX::XLDocument doc;
  std::string tablePath;
  if (defaultOID) {
    doc.open(GetTableFilePath());
    auto rows =
        doc.workbook().worksheet(doc.workbook().worksheetNames()[0]).rows();
    m_ridOid.clear();
    m_oidValueSnap.clear();
    m_writeOidRid.clear();
    //重启时
    for (auto row = ++rows.begin(); row != rows.end(); ++row) {
      //解析R-O-V
      auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
      std::string deviceName = colValues[0];
      std::string deviceID = colValues[1];
      std::string OID = colValues[3];
      std::string valueType = colValues[4];
      std::string SID = colValues[5];
      std::string valueAccess = colValues[6];
      std::string RID;

      MibValue mibValue(valueType, valueAccess);
      if (SID == "") {
        //是一个设备
        RID = deviceID;
        SID = "0";
        mibValue.value = deviceName;
        mibValue.status = XbrotherStatus::Normal;
      } else {
        RID = deviceID + '_' + SID;
        mibValue.value = valueAccess == "w"
                             ? mibArguments.unknownErrorValue  //只写测点
                             : mibArguments.defaultValue;      //可读测点
      }
      m_ridOid[RID] = OID;
      if (mibValue.valueAccess != ValueAccess::VRead) {
        //可写测点
        m_writeOidRid[OID] = RID;
      }
      m_oidValueSnap[OID] = mibValue;
      //解析设备序号
      SID = ConvertIDStyle(SID, '.');
      int index = OidNode(OID, SID).getIndex();
      if (deviceIndexMap.find(deviceName) == deviceIndexMap.end() ||
          deviceIndexMap[deviceName] < index) {
        deviceIndexMap[deviceName] = index;
      }
    }
  } else {
    //不信任用户上传的点表
    auto ro_snap = m_ridOid;
    auto ov_snap = m_oidValueSnap;
    auto or_snap = m_writeOidRid;
    m_ridOid.clear();
    m_oidValueSnap.clear();
    m_writeOidRid.clear();
    try {
      doc.open(GetTableFilePath());
      auto rows =
          doc.workbook().worksheet(doc.workbook().worksheetNames()[0]).rows();
      for (auto row = ++rows.begin(); row != rows.end(); ++row) {
        //解析R-O-V
        auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
        std::string deviceName = colValues[0];
        std::string deviceID = colValues[1];
        std::string OID = colValues[3];
        std::string valueType = colValues[4];
        std::string SID = colValues[5];
        std::string valueAccess = colValues[6];
        std::string RID;

        MibValue mibValue(valueType, valueAccess);
        if (SID == "") {
          //是一个设备
          RID = deviceID;
          SID = "0";
          mibValue.value = deviceName;
          mibValue.status = XbrotherStatus::Normal;
        } else {
          RID = deviceID + '_' + SID;
          mibValue.value = valueAccess == "w"
                               ? mibArguments.unknownErrorValue  //只写测点
                               : mibArguments.defaultValue;      //可读测点
        }
        m_ridOid[RID] = OID;
        if (mibValue.valueAccess != ValueAccess::VRead) {
          //可写测点
          m_writeOidRid[OID] = RID;
        }
        m_oidValueSnap[OID] = mibValue;
      }
    } catch (const std::exception& e) {
      //解析失败，保留原来的资源
      m_ridOid = ro_snap;
      m_oidValueSnap = ov_snap;
      m_writeOidRid = or_snap;
      Error("parse resource from diy error:{}", e.what());
      return false;
    };
    //解析成功，清空用于默认OID的序号资源
    deviceIndexMap.clear();
  }
  return true;
}

//先这么用吧
std::string MibManager::GetTableFilePath() {
  std::string filePath;
  if (defaultOID) {
    filePath =
        "/home/xbrother/projects/xboard.v2/X86_DEBUG/drivers/"
        "snmp_default.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
    filePath =
        "/xbrother/app/xtemplate/drivers/"
        "snmp_default.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
    filePath =
        "/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/"
        "snmp_default.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
  } else {
    filePath =
        "/home/xbrother/projects/xboard.v2/X86_DEBUG/drivers/"
        "snmp_diy.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
    filePath =
        "/xbrother/app/xtemplate/drivers/"
        "snmp_diy.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
    filePath =
        "/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/"
        "snmp_diy.xlsx";
    if (access(filePath.c_str(), F_OK) == 0) return filePath;
  }
  return "";
}

/**
 * @brief 切换id分割符的格式
 *
 * @param str id
 * @param formatChar 分割符字符, _ 或 .
 * @return ** void
 */
std::string MibManager::ConvertIDStyle(std::string str, const char formatChar) {
  switch (formatChar) {
    case '.':
      for (auto& s : str) {
        if (s == '_') s = formatChar;
      }
      break;
    case '_':
      for (auto& s : str) {
        if (s == '.') s = formatChar;
      }
      break;
    default:
      break;
  }
  return str;
}

}  // namespace xboard
}  // namespace xbrother