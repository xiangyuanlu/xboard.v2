#include "mib_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <thread>

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {
using internal::pkg::proto::common::ResourceIDs;

MibManager::MibManager() { defaultOID = true; }

// TODO:将初始化R-O-V分离
bool MibManager::Init(SnmpTableConf paths, ArgumentsConf arguments,
                      std::string systemOID) {
  //观察资源
  SharedResourceManager::GetInstance().Attach(GetInstance());
  tablePaths = paths;
  mibArguments = arguments;
  systemResource.first = systemOID;
  return true;
}
//初始化和更新时均会调用
bool MibManager::UpdateOption(bool defaultRule, std::string systemName) {
  //尚未上传自定义点表，不允许更新
  if (!defaultRule && !MibFile::Exist(tablePaths.diyTablePath)) return false;
  bool updateFlag = systemResource.second.empty() || defaultOID != defaultRule;
  defaultOID = defaultRule;
  systemResource.second = systemName;
  //初次调用或切换oid规则时才更新资源
  return updateFlag ? Update() : true;
}

//主动更新资源,同步更新
bool MibManager::Update(std::string flag) {
  SharedResourceManager::GetInstance().UpdateResource(flag, false);
  return true;
}

//应该避免频繁地加载、释放资源
// ps:外部主动调用时将会停止snmp服务端,不再有资源和值访问
void MibManager::FreeResource() {
  m_ridOid.clear();
  m_oidValueSnap.clear();
}

bool MibManager::GetExportFilePath(const std::string& params,
                                   std::string& result) {
  if (params == "default") {
    if (!Update(params)) return false;
    result = tablePaths.defaultTablePath;
  } else {
    result = tablePaths.diyTablePath;
  }
  if (!MibFile::Exist(result)) return false;
  return true;
}

bool MibManager::CheckFileAndLoad(std::string& result) {
  int vaildRes = MibFile::Valid(tablePaths.tempTablePath);
  if (vaildRes != FileCode::Valid) {
    result = MibFile::GetCodeMsg(vaildRes);
    return false;
  }
  std::string mvCmd =
      "mv " + tablePaths.tempTablePath + " " + tablePaths.diyTablePath;
  system(mvCmd.c_str());
  if (defaultOID) return true;
  //校验成功后，如果是自定义OID，立即应用
  return Update();
}

// cmdb中resource部分更新，可能是新增也可能是更新
void MibManager::OnPostResource(const std::string& str) {
  // 1解析cmdb中的资源
  auto resources = BuildResource(str);
  // 2解析点表中的资源
  std::vector<IDResource> idResources;
  std::string filePath =
      defaultOID ? tablePaths.allTablePath : tablePaths.diyTablePath;
  if (MibFile::BuildResource(filePath, idResources)) {
    // 3合并资源
    if (defaultOID) {
      std::vector<MibResource> newResource;
      resources = MergeDefaultResource(resources, idResources, newResource);
      // 3.1默认OID，需要保存新资源
      if (!newResource.empty())
        MibFile::AppendResource(tablePaths.allTablePath, newResource);
    } else {
      resources = MergeDIYResource(resources, idResources);
    }
    //如果更新了设备编码，可能导致多个rid同时指向一个oid，将原来的r-o删除
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (int i = 0, n = resources.size(); i < n; ++i) {
      auto& todeleteRID = resources[i].resourceID;
      //删除O-V
      if (!m_oidValueSnap.erase(m_ridOid[todeleteRID])) {
        //不应该出现
        Error("snmp north remove OID:{} error", m_ridOid[todeleteRID]);
      }
      //删除R-O
      m_ridOid.erase(todeleteRID);
    }
    ParseResource(resources);
  } else {
    Error("parse resource from {} error", filePath);
  }
}

void MibManager::OnDeviceDeleted(const std::string& rid) {
  //设备RID_XXX 一定是测点RID
  auto sidParten = rid + '_';
  std::size_t matchLen = sidParten.size();
  std::list<std::string> rids;
  //连带删除设备的测点
  for (auto it = m_ridOid.begin(); it != m_ridOid.end(); ++it) {
    if (it->first == rid || it->first.substr(0, matchLen) == sidParten)
      rids.push_back(it->first);
  }
  if (rids.empty()) return;
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  for (auto todeleteRID : rids) {
    //删除O-V
    if (!m_oidValueSnap.erase(m_ridOid[todeleteRID])) {
      //不应该出现
      Error("snmp north remove OID:{} error", m_ridOid[todeleteRID]);
    }
    //删除R-O
    m_ridOid.erase(todeleteRID);
  }
}

//查找m_ridOid,有该测点才更新
void MibManager::ProcessSpotValue(
    std::shared_ptr<std::vector<SpotValue>> spotValues) {
  for (int i = 0, n = spotValues->size(); i < n; ++i) {
    auto& spotValue = spotValues->at(i);
    if (m_ridOid.find(spotValue.resource_id) != m_ridOid.end()) {
      auto& OID = m_ridOid[spotValue.resource_id];
      m_oidValueSnap[OID].status = spotValue.status;
      if (m_oidValueSnap[OID].isInteger) {
        try {
          m_oidValueSnap[OID].value = std::stoi(spotValue.value);
        } catch (...) {
          m_oidValueSnap[OID].value = spotValue.value;
        }
      } else {
        m_oidValueSnap[OID].value = spotValue.value;
      }
    }
  }
}

bool MibManager::ExistOID(const std::string& oid) {
  return m_oidValueSnap.find(oid) != m_oidValueSnap.end();
}

std::string MibManager::GetWriteRID(const std::string& oid) {
  if (m_oidValueSnap.find(oid) != m_oidValueSnap.end()) {
    if (m_oidValueSnap[oid].valueAccess != ValueAccess::VRead) {
      return m_oidValueSnap[oid].resourceID;
    }
  }
  return mibArguments.unknownRid;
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
std::variant<int, std::string> MibManager::GetValue(const std::string& oid) {
  if (m_oidValueSnap[oid].status == XbrotherStatus::CommunicationError) {
    return mibArguments.disconnectValue;
  } else if (m_oidValueSnap[oid].status != XbrotherStatus::Normal) {
    return mibArguments.unknownErrorValue;
  }
  return m_oidValueSnap[oid].value;
}

// cmdb中resource全量更新
void MibManager::OnUpdate(const std::string& str, const std::string& flag) {
  if (defaultOID && flag != "default") {
    ParseResource(str);
    return;
  }
  auto resources = BuildResource(str);
  // 2解析点表中的资源
  std::vector<IDResource> idResources;
  bool targetRule = defaultOID || flag == "default";
  std::string filePath =
      targetRule ? tablePaths.allTablePath : tablePaths.diyTablePath;
  if (MibFile::BuildResource(filePath, idResources)) {
    // 3合并资源
    if (targetRule) {
      std::vector<MibResource> newResource;
      resources = MergeDefaultResource(resources, idResources, newResource);
      // 3.1默认OID，需要保存新资源
      if (!newResource.empty())
        MibFile::AppendResource(tablePaths.allTablePath, newResource);
      if (flag == "default") {
        //导出点表时的更新
        MibFile::SaveResource(tablePaths.defaultTablePath, resources,
                              systemResource);
        return;
      }
    } else {
      resources = MergeDIYResource(resources, idResources);
    }
    // 4刷新R-O-V
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    ResetResource();
    ParseResource(resources);
  } else {
    Error("parse resource from {} error", filePath);
  }
  // 1解析cmdb中的资源
  // auto resources = BuildResource(str);
  // // 2解析点表中的资源
  // std::vector<IDResource> idResources;
  // bool targetRule = defaultOID || flag == "default";
  // std::string filePath =
  //     targetRule ? tablePaths.allTablePath : tablePaths.diyTablePath;
  // if (MibFile::BuildResource(filePath, idResources)) {
  //   // 3合并资源
  //   if (targetRule) {
  //     std::vector<MibResource> newResource;
  //     resources = MergeDefaultResource(resources, idResources, newResource);
  //     // 3.1默认OID，需要保存新资源
  //     if (!newResource.empty())
  //       MibFile::AppendResource(tablePaths.allTablePath, newResource);
  //     if (flag == "default") {
  //       //导出点表时的更新
  //       MibFile::SaveResource(tablePaths.defaultTablePath, resources,
  //                             systemResource);
  //       return;
  //     }
  //   } else {
  //     resources = MergeDIYResource(resources, idResources);
  //   }
  //   // 4刷新R-O-V
  //   std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //   ResetResource();
  //   ParseResource(resources);
  // } else {
  //   Error("parse resource from {} error", filePath);
  // }
}

/*example
{
    "2.1.1.1.11.1.1": {
        "1号设备": "oid1",
        "2号设备": "oid2"
    },
    "2.1.1.1.11.1.2": {
        "1号设备": "oid3",
        "2号设备": "oid4"
    }
}
*/
nlohmann::json MibManager::GetMapper() {
  nlohmann::json res;
  if (MibFile::Exist(tablePaths.allTablePath)) {
    std::lock_guard<std::mutex> lock(m_mtxDefaultFile);
    std::ifstream ifStream(tablePaths.allTablePath);
    try {
      res = nlohmann::json::parse(ifStream);
    } catch (const std::exception& e) {
      Error("GetMappingTable from exist error:{}", e.what());
    }
    ifStream.close();
  }
  return res;
}

bool MibManager::SaveMapper(const nlohmann::json& mapper) {
  auto res = mapper.dump();
  std::lock_guard<std::mutex> lock(m_mtxDefaultFile);
  std::ofstream ofStream(tablePaths.allTablePath);
  ofStream.write(res.c_str(), res.size());
  ofStream.close();
  return true;
}

std::vector<MibResource> MibManager::BuildResource(const std::string& str) {
  std::vector<MibResource> resVector;
  if (str.size() < 10) {
    Info("get empty resource from cmdb : is it really what you want?");
    return resVector;
  }
  nlohmann::json resourceJson;
  try {
    resourceJson = nlohmann::json::parse(str);
  } catch (const std::exception& e) {
    Error("parse resource from cmdb error:{}", e.what());
    return resVector;
  }
  // auto mapper = GetMapper();
  //  ps:resourceJson为一个类二维数组,以设备类型分组,组内按照resource_id排序
  //每组第一个元素为spot list,第二个以后为device list
  for (std::size_t i = 0, groupSize = resourceJson.size(); i < groupSize; i++) {
    //如果有该设备类型,至少有一组测点和一个设备
    auto& resourceGroup = resourceJson[i];
    for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
      //解析设备
      MibResource deviceResource;
      deviceResource.isDevice = true;
      auto& deviceBaseInfo = resourceGroup[j];
      auto& deviceAttrInfo = deviceBaseInfo["attributes"];
      deviceResource.resourceID = deviceBaseInfo["resource_id"];
      deviceResource.ridDelegate.first = deviceBaseInfo["device_id"];
      deviceResource.deviceName = deviceResource.spotName =
          deviceAttrInfo["name"];
      deviceResource.deviceType = deviceAttrInfo["device_type"];
      std::string transfer = deviceAttrInfo["transfer"];
      //提取需要的transfer参数(至多查找三次';')
      int pEnd, pLen;
      int pTagTime = 0;
      for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
        if (transfer[pEnd] == ';') {
          pTagTime++;
          if (pTagTime > 2) break;
        }
      }
      deviceResource.transferParams = transfer.substr(0, pEnd);
      resVector.emplace_back(deviceResource);
      //解析该设备的一组测点
      auto& spotArrayJson = resourceGroup[0]["data"];
      for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
        //基本信息与设备相同
        MibResource spotResource = deviceResource;
        spotResource.isDevice = false;
        auto& spotInfo = spotArrayJson[si];
        std::string mapID = spotInfo["map_ids"];
        spotResource.resourceID = deviceResource.resourceID + '_' + mapID;
        spotResource.spotName = spotInfo["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = spotInfo["value_type"];
        spotResource.valueType =
            value_type[0] == 'i' ? "INTEGER" : "DisplayString";
        spotResource.ridDelegate.second = mapID;
        spotResource.access = spotInfo["access"];
        spotResource._unit = spotInfo["unit"];
        spotResource.valueEnum = spotInfo["mapper"];
        resVector.emplace_back(spotResource);
      }
    }
  }
  return resVector;
}

//从cmdb获取resource,保留了树形结构，不生成OID，需要经过解析
// std::vector<MibResource> MibManager::BuildResource(const std::string& str) {
//   if (str.size() < 10) {
//     Info("get empty resource from cmdb : is it really what you want?");
//     return std::vector<MibResource>();
//   }
//   nlohmann::json resourceJson;
//   try {
//     resourceJson = nlohmann::json::parse(str);
//   } catch (const std::exception& e) {
//     Error("parse resource from cmdb error:{}", e.what());
//     return std::vector<MibResource>();
//   }
//   // ps:resourceJson为一个类二维数组,以设备类型分组,组内按照resource_id排序
//   //每组第一个元素为spot list,第二个以后为device list
//   std::vector<MibResource> resVector;
//   for (std::size_t i = 0, groupSize = resourceJson.size(); i < groupSize;
//   i++) {
//     //如果有该设备类型,至少有一组测点和一个设备
//     auto& resourceGroup = resourceJson[i];
//     for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
//       //解析设备
//       MibResource deviceResource;
//       deviceResource.isDevice = true;
//       auto& deviceBaseInfo = resourceGroup[j];
//       auto& deviceAttrInfo = deviceBaseInfo["attributes"];
//       deviceResource.resourceID = deviceBaseInfo["resource_id"];
//       deviceResource.MIB_ID.deviceID = deviceBaseInfo["device_id"];
//       deviceResource.deviceName = deviceResource.spotName =
//           deviceAttrInfo["name"];
//       deviceResource.deviceType = deviceAttrInfo["device_type"];
//       std::string transfer = deviceAttrInfo["transfer"];
//       //提取需要的transfer参数(至多查找三次';')
//       int pEnd, pLen;
//       int pTagTime = 0;
//       for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
//         if (transfer[pEnd] == ';') {
//           pTagTime++;
//           if (pTagTime > 2) break;
//         }
//       }
//       deviceResource.transferParams = transfer.substr(0, pEnd);
//       resVector.emplace_back(deviceResource);
//       //解析该设备的一组测点
//       auto& spotArrayJson = resourceGroup[0]["data"];
//       for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
//         //基本信息与设备相同
//         MibResource spotResource = deviceResource;
//         spotResource.isDevice = false;
//         auto& spotInfo = spotArrayJson[si];
//         std::string mapID = spotInfo["map_ids"];
//         spotResource.resourceID = deviceResource.resourceID + '_' + mapID;
//         spotResource.spotName = spotInfo["name"];
//         //只有int系列类型被视为INTEGER，其余为DisplayString
//         std::string value_type = spotInfo["value_type"];
//         spotResource.valueType =
//             value_type[0] == 'i' ? "INTEGER" : "DisplayString";
//         spotResource.MIB_ID.spotID = mapID;
//         spotResource.access = spotInfo["access"];
//         spotResource._unit = spotInfo["unit"];
//         spotResource.valueEnum = spotInfo["mapper"];
//         resVector.emplace_back(spotResource);
//       }
//     }
//   }
//   return resVector;
// }

/**
 * @brief
 * 合并使用默认OID的资源，如果总表中有，就采用总表资源，否则根据待加载的资源生成新的资源
 *
 * @param mibResources 待加载的资源
 * @param idResources 总表资源 device_id+map_id<->OID
 * @param newResource 输出，待添加到总表的资源
 * @return std::vector<MibResource> 合并后的资源，必须更新R-O-V
 */
std::vector<MibResource> MibManager::MergeDefaultResource(
    std::vector<MibResource>& mibResources,
    std::vector<IDResource>& idResources,
    std::vector<MibResource>& newResource) {
  // mibResources是rid排序,idResources是设备序号排序
  //如果mibResources能在idResources中找到IDResource，那么一定已经按设备序号排序了

  //已有映射
  std::vector<MibResource> baseResources;
  //设备类型-设备序号
  std::unordered_map<std::string, int> deviceIndexMap;
  // TODO优化确定最大设备序号的算法
  for (int i = 0, n = idResources.size(); i < n; ++i) {
    OidNode oidNode(idResources[i].OID, idResources[i].spotID);
    deviceIndexMap[oidNode.getDeviceType()] = oidNode.getIndex();
  }
  int idResourceSize = idResources.size();
  // TODO优化查询算法
  for (int i = 0, n = mibResources.size(); i < n; ++i) {
    auto resource = mibResources[i];
    int j = 0;
    bool flag = false;
    while (j < idResourceSize) {
      if (resource.MIB_ID.Equal(idResources[j])) {
        resource.MIB_ID = idResources[j];
        flag = true;
        break;
      }
      ++j;
    }
    if (flag) {
      baseResources.emplace_back(resource);
    } else {
      newResource.emplace_back(resource);
    }
  }
  if (newResource.empty()) return baseResources;
  // 解析新的resource，生成OID
  for (int i = 0, n = newResource.size(); i < n; i++) {
    auto deviceType = newResource[i].deviceType;
    std::string p_sid;
    if (newResource[i].isDevice) {
      if (deviceIndexMap.find(deviceType) == deviceIndexMap.end()) {
        deviceIndexMap[deviceType] = 1;
      } else {
        deviceIndexMap[deviceType]++;
      }
      p_sid = "0";
    } else {
      p_sid = OidNode::ConvertIDStyle(newResource[i].MIB_ID.spotID, '.');
    }
    newResource[i].deviceIndex = deviceIndexMap[deviceType];
    newResource[i].MIB_ID.OID =
        OidNode(deviceType, p_sid, newResource[i].deviceIndex).getOID();
  }
  baseResources.insert(baseResources.end(), newResource.begin(),
                       newResource.end());
  return baseResources;
}

/**
 * @brief 合并使用自定义OID的资源，只采用自定义点表的资源
 *
 * @param mibResources 待加载的资源
 * @param idResources 自定义表资源 device_id+map_id<->OID
 * @return std::vector<MibResource> 合并后的资源，必须更新R-O-V
 */
std::vector<MibResource> MibManager::MergeDIYResource(
    std::vector<MibResource>& mibResources,
    std::vector<IDResource>& idResources) {
  //自定义OID,向点表合并
  int mibResourceIndex;
  std::vector<MibResource> res;
  for (int i = idResources.size() - 1; i >= 0; --i) {
    mibResourceIndex = mibResources.size() - 1;
    while (mibResourceIndex >= 0) {
      if (idResources[i].Equal(mibResources[mibResourceIndex].MIB_ID)) {
        mibResources[mibResourceIndex].MIB_ID.OID = idResources[i].OID;
        res.emplace_back(mibResources[mibResourceIndex]);
        //可加下面这一行可不加，分场景效率不同
        mibResources.erase(mibResources.begin() + mibResourceIndex);
        break;
      } else {
        --mibResourceIndex;
      }
    }
  }
  return res;
}

bool MibManager::ParseResource(const std::string& str) {
  //考虑内存不足的问题,直接解析r-o-v
  if (str.size() < 10) {
    Info("get empty resource from cmdb : is it really what you want?");
    ResetResource();
    return true;
  }
  //一个类二维数组,以设备类型分组,组内按照resource_id排序
  //每组第一个元素为spot list,第二个以后为device list
  nlohmann::json resourceJson;
  try {
    resourceJson = nlohmann::json::parse(str);
  } catch (const std::exception& e) {
    Error("parse resource from cmdb error:{}", e.what());
    return false;
  }
  auto mapper = GetMapper();
  bool updateMapper = false;
  //完全信任cmdb和映射表的资源
  ResetResource();
  try {
    for (std::size_t i = 0, groupSize = resourceJson.size(); i < groupSize;
         i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      auto& resourceGroup = resourceJson[i];
      std::string deviceType = resourceGroup[0]["device_type"];
      //该类型的设备映射表
      nlohmann::json deviceMapper;
      int deviceIndex;
      if (mapper.find(deviceType) != mapper.end()) {
        deviceMapper = mapper[deviceType];
        deviceIndex = deviceMapper.size();
      } else {
        deviceIndex = 0;
      }
      //需要添加mapper
      bool addDeviceFlag = false;
      for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
        //解析设备
        auto& deviceBaseInfo = resourceGroup[j];
        //根据设备编码确定OID,总是沿用已有的
        std::string device_id = deviceBaseInfo["device_id"];
        std::string oid;
        if (deviceMapper.find(device_id) != deviceMapper.end()) {
          oid = deviceMapper[device_id];
        } else {
          deviceIndex++;
          oid = OidNode::getOIDFromDefault(deviceType, "0", deviceIndex);
          deviceMapper[device_id] = oid;
          addDeviceFlag = true;
        }

        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        MibValue mibValue((std::string)deviceBaseInfo["attributes"]["name"]);
        mibValue.resourceID = deviceResource_id;
        m_ridOid[deviceResource_id] = oid;
        m_oidValueSnap[oid] = mibValue;

        //解析该设备的一组测点
        auto& spotArrayJson = resourceGroup[0]["data"];
        for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
          auto& spotInfo = spotArrayJson[si];

          std::string sid = spotInfo["map_ids"];
          oid = OidNode::getOIDFromDefault(deviceType, sid, deviceIndex);
          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"]);
          spotMibValue.isInteger = isInteger;
          m_oidValueSnap[oid] = spotMibValue;
        }
      }
      //该类型的资源解析结束,检查是否需要更新映射表
      if (addDeviceFlag) {
        mapper[deviceType] = deviceMapper;
        updateMapper = true;
      }
    }
    //子线程去保存资源
    if (updateMapper) {
      std::thread save_thread(&MibManager::SaveMapper, this, mapper);
      save_thread.detach();
    }
  } catch (const std::exception& e) {
    Error(
        "beyond recovery error:{} happend when parse resource from cmdb !"
        "remove the mapping file in:{} and try to restart snmp north",
        e.what(), tablePaths.allTablePath);
    return false;
  }
  return true;
}

bool MibManager::ParseResource(
    const std::string& str,
    const std::unordered_map<std::pair<std::string, std::string>, std::string,
                             hash_pair>& mapper) {
  //考虑内存不足的问题,直接解析r-o-v
  if (str.size() < 10) {
    Info("get empty resource from cmdb : is it really what you want?");
    ResetResource();
    return true;
  }
  //一个类二维数组,以设备类型分组,组内按照resource_id排序
  //每组第一个元素为spot list,第二个以后为device list
  nlohmann::json resourceJson;
  try {
    resourceJson = nlohmann::json::parse(str);
  } catch (const std::exception& e) {
    Error("parse resource from cmdb error:{}", e.what());
    return false;
  }
  ResetResource();
  try {
    for (std::size_t i = 0, groupSize = resourceJson.size(); i < groupSize;
         i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      auto& resourceGroup = resourceJson[i];
      std::string deviceType = resourceGroup[0]["device_type"];
      //该类型的设备映射表
      nlohmann::json deviceMapper;
      int deviceIndex;
      if (mapper.find(deviceType) != mapper.end()) {
        deviceMapper = mapper[deviceType];
        deviceIndex = deviceMapper.size();
      } else {
        deviceIndex = 0;
      }
      //需要添加mapper
      bool addDeviceFlag = false;
      for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
        //解析设备
        auto& deviceBaseInfo = resourceGroup[j];
        //根据设备编码确定OID,总是沿用已有的
        std::string device_id = deviceBaseInfo["device_id"];
        std::string oid;
        if (deviceMapper.find(device_id) != deviceMapper.end()) {
          oid = deviceMapper[device_id];
        } else {
          deviceIndex++;
          oid = OidNode::getOIDFromDefault(deviceType, "0", deviceIndex);
          deviceMapper[device_id] = oid;
          addDeviceFlag = true;
        }

        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        MibValue mibValue((std::string)deviceBaseInfo["attributes"]["name"]);
        mibValue.resourceID = deviceResource_id;
        m_ridOid[deviceResource_id] = oid;
        m_oidValueSnap[oid] = mibValue;

        //解析该设备的一组测点
        auto& spotArrayJson = resourceGroup[0]["data"];
        for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
          auto& spotInfo = spotArrayJson[si];

          std::string sid = spotInfo["map_ids"];
          oid = OidNode::getOIDFromDefault(deviceType, sid, deviceIndex);
          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"]);
          spotMibValue.isInteger = isInteger;
          m_oidValueSnap[oid] = spotMibValue;
        }
      }
    }
  } catch (const std::exception& e) {
    Error(
        "beyond recovery error:{} happend when parse resource from cmdb !"
        "remove the mapping file in:{} and try to restart snmp north",
        e.what(), tablePaths.allTablePath);
    return false;
  }
  return true;
}

//解析R-O-V
void MibManager::ParseResource(std::vector<MibResource>& resources) {
  for (int i = 0, n = resources.size(); i < n; i++) {
    //解析一个resource
    auto& mibResource = resources[i];
    m_ridOid[mibResource.resourceID] = mibResource.OID;
    MibValue mibValue(mibResource.resourceID, mibResource.access);
    if (mibResource.isDevice) {
      mibValue.status = XbrotherStatus::Normal;
      mibValue.value = mibResource.deviceName;
    } else {
      //必须显式确定值类型
      mibValue.isInteger = mibResource.valueType[0] == 'i';
      mibValue.value = mibResource.access == "w"
                           ? mibArguments.unknownErrorValue  //只写测点
                           : mibArguments.defaultValue;      //可读测点
    }
    m_oidValueSnap[mibResource.OID] = mibValue;
  }
}

void MibManager::ResetResource() {
  FreeResource();
  // 更新静态资源
  MibValue sysValue(systemResource.second);
  m_oidValueSnap[systemResource.first] = sysValue;
}

}  // namespace xboard
}  // namespace xbrother