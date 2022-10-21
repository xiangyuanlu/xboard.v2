#include "mib_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <nlohmann/json.hpp>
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
  //防止总表被人更改
  int fileCode = MibFile::Valid(paths.allTablePath);
  if (fileCode != FileCode::Valid) {
    Info(
        "snmp north rebuild map table because the previous in:{} "
        ":{}, you should never edit it!",
        paths.allTablePath, MibFile::GetCodeMsg(fileCode));
    MibFile::WriteEmptyExcel(paths.allTablePath);
  }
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
      if (0 == m_oidValueSnap[OID].value.index()) {
        m_oidValueSnap[OID].value = std::stoi(spotValue.value);
      } else {
        m_oidValueSnap[OID].value = spotValue.value.c_str();
      }
      m_oidValueSnap[OID].status = spotValue.status;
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
std::variant<int, const char*> MibManager::GetValue(const std::string& oid) {
  if (m_oidValueSnap[oid].status == XbrotherStatus::CommunicationError) {
    return mibArguments.disconnectValue.c_str();
  } else if (m_oidValueSnap[oid].status != XbrotherStatus::Normal) {
    return mibArguments.unknownErrorValue.c_str();
  }
  return m_oidValueSnap[oid].value;
}

// cmdb中resource全量更新
void MibManager::OnUpdate(const std::string& str, const std::string& flag) {
  // 1解析cmdb中的资源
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
}

//从cmdb获取resource,格式/r/n{}/r/n{}，不生成OID，需要经过解析
std::vector<MibResource> MibManager::BuildResource(const std::string& str) {
  if (str.size() < 10) {
    Info("get empty resource from cmdb : is it really what you want?");
    return std::vector<MibResource>();
  }
  // PS：返回的resource以RID排序，一个设备后面跟着他的测点
  std::size_t beg = 2;
  std::size_t end = 2;
  std::vector<MibResource> resVector;
  while (beg >= end) {
    end = str.find_first_of("\r\n", beg);
    std::string token;
    if (end != std::string::npos) {
      token = str.substr(beg, end - beg);
      beg = end + 2;
    } else {
      //解析到最后一个resource，找不到下一个/r/n
      token = str.substr(beg);
    }
    try {
      MibResource resource;
      nlohmann::json tokenJson;
      tokenJson = nlohmann::json::parse(token);
      // attributes字段是一个json的字符串(已知bug：采集器上有时会被解析成object)
      nlohmann::json attrJson;
      if (tokenJson["attributes"].is_string()) {
        std::string attr = tokenJson["attributes"];
        attrJson = nlohmann::json::parse(attr);
      } else {
        attrJson = tokenJson["attributes"];
      }
      if (attrJson["device_type"].empty()) {
        //是一个测点，从父节点查找设备信息,并且父节点设备一定在resVector尾部
        resource = resVector[resVector.size() - 1];
        resource.isDevice = false;
        resource.resourceID = tokenJson["resource_id"];
        resource.spotName = attrJson["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = attrJson["value_type"];
        resource.valueType = value_type[0] == 'i' ? "INTEGER" : "DisplayString";
        resource.MIB_ID.spotID = attrJson["map_ids"];
        resource.access = attrJson["access"];
        resource._unit = attrJson["unit"];
        resource.valueEnum = attrJson["mapper"];
      } else {
        //是一个设备
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"];
        resource.deviceName = resource.spotName = attrJson["name"];
        resource.MIB_ID.deviceID = tokenJson["device_id"];
        resource.deviceType = attrJson["device_type"];
        std::string transfer = attrJson["transfer"];
        //提取需要的transfer参数(至多查找三次';')
        int pEnd, pLen;
        int pTagTime = 0;
        for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
          if (transfer[pEnd] == ';') {
            pTagTime++;
            if (pTagTime > 2) break;
          }
        }
        resource.transferParams = transfer.substr(0, pEnd);
      }
      resVector.emplace_back(resource);
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    };
  }
  return resVector;
}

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

//解析R-O-V
void MibManager::ParseResource(std::vector<MibResource>& resources) {
  for (int i = 0, n = resources.size(); i < n; i++) {
    //解析一个resource
    auto& mibResource = resources[i];
    m_ridOid[mibResource.resourceID] = mibResource.MIB_ID.OID;
    MibValue mibValue(mibResource.resourceID, mibResource.valueType,
                      mibResource.access);
    if (mibResource.isDevice) {
      mibValue.status = XbrotherStatus::Normal;
      mibValue.value = mibResource.deviceName.c_str();
    } else {
      mibValue.value = mibResource.access == "w"
                           ? mibArguments.unknownErrorValue.c_str()  //只写测点
                           : mibArguments.defaultValue.c_str();  //可读测点
    }
    m_oidValueSnap[mibResource.MIB_ID.OID] = mibValue;
  }
}

void MibManager::ResetResource() {
  FreeResource();
  // 更新静态资源
  MibValue sysValue(systemResource.second.c_str());
  m_oidValueSnap[systemResource.first] = sysValue;
}

}  // namespace xboard
}  // namespace xbrother