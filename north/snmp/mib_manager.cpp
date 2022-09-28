#include "mib_manager.h"

#include <OpenXLSX.hpp>
#include <iostream>

#include "pkg/util/log/log.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
namespace xbrother {
namespace xboard {

MibManager::MibManager() { defaultOID = true; }

void MibManager::Init() {
  SharedResourceManager::GetInstance().Attach(GetInstance());
  SharedResourceManager::GetInstance().UpdateResource();
}

void MibManager::Update(bool defaultRule) {}

// cmdb中resource有更新
void MibManager::OnUpdate(const std::string& str) {
  auto resVector = BuildResource(str);
  if (ParseResource(resVector)) {
    SaveResource(resVector);
  }
}

//查找m_ridOidSnap,有该测点才更新
void MibManager::ProcessSpotValue(
    std::shared_ptr<std::vector<SpotValue>> spotValues) {
  std::string RID, OID;
  for (int i = 0, n = spotValues->size(); i < n; ++i) {
    RID = spotValues->at(i).resource_id;
    if (m_ridOidSnap.find(RID) != m_ridOidSnap.end()) {
      OID = m_ridOidSnap[RID];
      m_oidValueSnap[OID] = std::make_shared<SpotValue>(spotValues->at(i));
    }
  }
}

std::string MibManager::GetValue(const std::string& oid) {
  if (m_oidValueSnap.find(oid) != m_oidValueSnap.end()) {
    return m_oidValueSnap[oid]->value;
  }
  return "-99997";
}

std::string MibManager::GetNextOID(const std::string& oid) {
  auto it = m_oidValueSnap.find(oid);
  if (it != m_oidValueSnap.end()) {
    ++it;
    if (it != m_oidValueSnap.end()) {
      return it->first;
    } else {
      return "1";  //遍历到最后一个oid
    }
  }
  return "-1";  //不存在的oid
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
      } else {
        //否则是一个测点，从父节点查找设备信息,并且父节点设备一定在尾部
        resource = resVector[resVector.size() - 1];
        resource.spotName = attrJson["name"].GetString();
        resource.valueType = attrJson["value_type"].GetString();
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

//保存resource到默认点表
void MibManager::SaveResource(std::vector<MibResource>& resVector) {
  OpenXLSX::XLDocument doc;
  doc.open(
      "/home/xbrother/projects/xboard.v2/X86_DEBUG/drivers/snmp_default.xlsx");
  auto sheet = doc.workbook().worksheet("sheet1");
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
  //完全信任从cmdb解析出的资源
  m_oidValueSnap.clear();
  auto ro_snap = m_ridOidSnap;
  m_ridOidSnap.clear();
  for (int i = 0, n = resVector.size(); i < n; i++) {
    bool isDevice = resVector[i].spotName == resVector[i].deviceName;
    std::string RID = isDevice
                          ? resVector[i].deviceID
                          : resVector[i].deviceID + '_' + resVector[i].spotID;
    if (ro_snap.find(RID) != ro_snap.end()) {
      resVector[i].OID = ro_snap[RID];
    } else {
      int index;
      // index等于该类设备index+1
      if (isDevice) {
        if (deviceIndexMap.find(resVector[i].deviceName) ==
            deviceIndexMap.end()) {
          index = deviceIndexMap[resVector[i].deviceName] = 1;
        } else {
          index = ++deviceIndexMap[resVector[i].deviceName];
        }
        resVector[i].OID = OidNode(resVector[i].deviceType, index).getOID();
      } else {
        index = deviceIndexMap[resVector[i].deviceName];
        std::string SID = ConvertIDStyle(resVector[i].spotID, '.');
        resVector[i].OID =
            OidNode(resVector[i].deviceType, index, SID).getOID();
      }
    }
    m_ridOidSnap[RID] = resVector[i].OID;
  }
  return true;
}

/*从点表解析resource
0         1       3       5       9
A         B       D       F       J
设备名称  设备ID  信号点OID 测点ID  设备类型
 */
bool MibManager::ParseResource() {
  OpenXLSX::XLDocument doc;
  auto ro_snap = m_ridOidSnap;
  try {
    //不信任用户上传的点表
    doc.open(
        "/home/xbrother/projects/xboard.v2/X86_DEBUG/drivers/"
        "snmp_div.xlsx");
    auto rows = doc.workbook().worksheet("sheet1").rows();
    if (defaultOID) {
      //重启时
      for (auto row = ++rows.begin(); row != rows.end(); ++row) {
        //解析RID与OID映射关系

        auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
        std::string deviceID = colValues[1];
        std::string OID = colValues[3];
        std::string SID = colValues[5];
        std::string RID;
        if (SID == "") {
          RID = deviceID;
          SID = "0";
        } else {
          RID = deviceID + '_' + SID;
        }
        m_ridOidSnap[RID] = OID;
        //解析设备序号
        std::string deviceName = colValues[0];
        SID = ConvertIDStyle(SID, '.');
        int index = OidNode(OID, SID).getIndex();
        if (deviceIndexMap.find(deviceName) == deviceIndexMap.end() ||
            deviceIndexMap[deviceName] < index) {
          deviceIndexMap[deviceName] = index;
        }
      }
    } else {
      //自定义点表
      for (auto row = ++rows.begin(); row != rows.end(); ++row) {
        //解析RID与OID映射关系

        auto colValues = std::vector<OpenXLSX::XLCellValue>(row->values());
        std::string deviceID = colValues[1];
        std::string OID = colValues[3];
        std::string SID = colValues[5];
        std::string RID;
        if (SID == "") {
          RID = deviceID;
          SID = "0";
        } else {
          RID = deviceID + '_' + SID;
        }
        m_ridOidSnap[RID] = OID;
      }
    }
  } catch (const std::exception& e) {
    //解析失败，保留原来的R-O映射关系
    m_ridOidSnap = ro_snap;
    Error("parse resource from diy error:{}", e.what());
  };
}

// std::variant<int64_t, double, std::string> MibManager::GetValue(
//     const std::string& OID) {
//   std::variant<int64_t, double, std::string> ret;
//   if (m_oidValueSnap.count(OID)) {
//     auto pv = m_oidValueSnap[OID];
//     // pv->ret;
//   }
//   return ret;
// }

// void MibManager::Clear() {
//   // map要回收
//   // m_spotValueSnap.clear();
//   // m_oidValueSnap.clear();
// }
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