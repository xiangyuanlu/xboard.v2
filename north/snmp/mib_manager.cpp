//已知缺陷：使用rapidjson，如果数据格式错误将直接导致断言失败崩溃
// TODO:考虑使用<nlohmann/json.hpp>库替换
// sheet.row(i).values().clear()实际上并不会真正删除行，重新读点表会读到空行
#include "mib_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>
#include <thread>

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "pkg/util/log/log.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
namespace xbrother {
namespace xboard {
using internal::pkg::proto::common::ResourceIDs;

MibManager::MibManager() { defaultOID = true; }

// TODO:将初始化R-O-V分离
bool MibManager::Init(SnmpTableConf paths, ArgumentsConf arguments,
                      std::string systemOID) {
  //防止总表被人更改
  int fileCode = MibFile::Valid(paths.defaultTablePath);
  if (fileCode != FileCode::Valid) {
    Info(
        "snmp north rebuild default table because the previous in:{} "
        ":{}, you should never edit it!",
        paths.defaultTablePath, MibFile::GetCodeMsg(fileCode));
    MibFile::WriteEmptyExcel(paths.defaultTablePath);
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
  defaultOID = defaultRule;
  systemResource.second = systemName;
  return Update();
}
//主动更新资源,同步更新
bool MibManager::Update() {
  TimingUpdate();
  return true;
}

//应该避免频繁地加载、释放资源
void MibManager::FreeResource() {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  m_ridOid.clear();
  m_oidValueSnap.clear();
}

bool MibManager::GetExportFilePath(const std::string& params,
                                   std::string& result) {
  bool defaultOIDRule = params == "default";
  if (defaultOIDRule) {
    bool res = Update();
    if (!res) return res;
    result = tablePaths.tempTablePath;
    return true;
  }
  if (!MibFile::Exist(tablePaths.diyTablePath)) return false;
  result = tablePaths.diyTablePath;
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

void MibManager::OnResourceAdded(const std::string& rids) {
  //只添加已经被记录在点表的resource，否则外界是感知不到的
  //还原resource_id
  // ResourceIDs rids_pb;
  // rids_pb.ParseFromString(rids);
  // for (int i = 0, n = rids_pb.resource_id_size(); i < n; i++) {
  //   auto rid = rids_pb.resource_id(i);
  // }

  //只拿到resource_id无法更新MIbValue,直接通知cmdb更新
  std::thread thread_update_resource(&MibManager::TimingUpdate, this, 1000);
  thread_update_resource.detach();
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
      m_oidValueSnap[OID].value = spotValue.value;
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
  auto _type = m_oidValueSnap[oid].valueType;
  if (SnmpValueType::Integer == _type) {
    return std::stoi(m_oidValueSnap[oid].value);
  }
  return m_oidValueSnap[oid].value.c_str();
}

// cmdb中resource有更新
void MibManager::OnUpdate(const std::string& str) {
  auto resources = BuildResource(str);
  if (!resources.empty()) {
    std::vector<IDResource> idResources;
    std::string filePath =
        defaultOID ? tablePaths.defaultTablePath : tablePaths.diyTablePath;
    if (MibFile::BuildResource(filePath, idResources)) {
      resources = defaultOID ? MergeDefaultResource(resources, idResources)
                             : MergeDIYResource(resources, idResources);
      FreeResource();
      ParseResource(resources);
      if (defaultOID) {
        MibFile::SaveResource(tablePaths.tempTablePath, resources,
                              systemResource);
      }
    } else {
      Error("parse resource from {} error", filePath);
    }
  }
}

void MibManager::TimingUpdate(unsigned int milliseconds) {
  bool async = milliseconds > 0;
  if (async) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
  }
  SharedResourceManager::GetInstance().UpdateResource(async);
}

//从cmdb获取resource,格式/r/n{}/r/n{}，不生成OID，需要经过解析
std::vector<MibResource> MibManager::BuildResource(const std::string& str) {
  if (str.size() < 10) {
    Error("parse resource from cmdb error: is empty!");
    return std::vector<MibResource>();
  }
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
    rapidjson::Document tokenJson;
    try {
      tokenJson.Parse(token.c_str());
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    }
    // parentID = tokenJson["parent_id"].GetString();
    // attributes字段是一个json的字符串
    rapidjson::Document attrJson;
    try {
      attrJson.Parse(tokenJson["attributes"].GetString());
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    }
    if (attrJson.HasMember("device_type")) {
      try {
        //是一个设备,默认是测点
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"].GetString();
        resource.deviceName = resource.spotName = attrJson["name"].GetString();
        resource.MIB_ID.deviceID = tokenJson["device_id"].GetString();
        resource.deviceType = attrJson["device_type"].GetString();
        std::string transfer = attrJson["transfer"].GetString();
        //提取需要的transfer参数(查找两次';')
        int pEnd, pLen;
        int pTagTime = 0;
        for (pEnd = 1, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
          if (transfer[pEnd] == ';') {
            pTagTime++;
            if (pTagTime > 1) break;
          }
        }
        resource.transferParams = transfer.substr(0, pEnd);
      } catch (const std::exception& e) {
        Error("parse resource: {} from cmdb error:{}", token, e.what());
        continue;
      }
    } else {
      try {
        //否则是一个测点，从父节点查找设备信息,并且父节点设备一定在尾部
        resource = resVector[resVector.size() - 1];
        resource.isDevice = false;
        resource.resourceID = tokenJson["resource_id"].GetString();
        resource.spotName = attrJson["name"].GetString();
        //只有int系列类型被视为INTEGER，其余为DisplayString
        resource.valueType = attrJson["value_type"].GetString()[0] == 'i'
                                 ? "INTEGER"
                                 : "DisplayString";
        resource.MIB_ID.spotID = attrJson["map_ids"].GetString();
        resource.access = attrJson["access"].GetString();
        resource._unit = attrJson["unit"].GetString();
        resource.valueEnum = attrJson["mapper"].GetString();
      } catch (const std::exception& e) {
        Error("parse resource: {} from cmdb error:{}", token, e.what());
        continue;
      }
    }
    resVector.emplace_back(resource);
    //解析token，即一个resource的json
    // try {
    //   MibResource resource;
    //   rapidjson::Document tokenJson;
    //   tokenJson.Parse(token.c_str());
    //   // parentID = tokenJson["parent_id"].GetString();
    //   // attributes字段是一个json的字符串
    //   rapidjson::Document attrJson;
    //   attrJson.Parse(tokenJson["attributes"].GetString());
    //   if (attrJson.HasMember("device_type")) {
    //     //是一个设备,默认是测点
    //     resource.isDevice = true;
    //     resource.resourceID = tokenJson["resource_id"].GetString();
    //     resource.deviceName = resource.spotName =
    //     attrJson["name"].GetString(); resource.MIB_ID.deviceID =
    //     tokenJson["device_id"].GetString(); resource.deviceType =
    //     attrJson["device_type"].GetString();
    //     // TODO过滤不需要的通信参数
    //     resource.transferParams = attrJson["transfer"].GetString();
    //   } else {
    //     //否则是一个测点，从父节点查找设备信息,并且父节点设备一定在尾部
    //     resource = resVector[resVector.size() - 1];
    //     resource.isDevice = false;
    //     resource.resourceID = tokenJson["resource_id"].GetString();
    //     resource.spotName = attrJson["name"].GetString();
    //     //只有int系列类型被视为INTEGER，其余为DisplayString
    //     resource.valueType = attrJson["value_type"].GetString()[0] == 'i'
    //                              ? "INTEGER"
    //                              : "DisplayString";
    //     resource.MIB_ID.spotID = attrJson["map_ids"].GetString();
    //     resource.access = attrJson["access"].GetString();
    //     resource._unit = attrJson["unit"].GetString();
    //     resource.valueEnum = attrJson["mapper"].GetString();
    //   }
    //   resVector.emplace_back(resource);
    // } catch (const std::exception& e) {
    //   Error("parse resource: {} from cmdb error:{}", token, e.what());
    //   continue;
    // };

    if (beg < end) break;
  }
  return resVector;
}

// TODO 优化合并算法

std::vector<MibResource> MibManager::MergeDefaultResource(
    std::vector<MibResource>& mibResources,
    std::vector<IDResource>& idResources) {
  //默认oid，向cmdb合并，新的映射资源存到点表中
  // mibResources是rid排序,idResources是设备序号排序
  //如果mibResources能在idResources中找到IDResource，那么一定已经按设备序号排序了

  //已有映射
  std::vector<MibResource> baseResources;
  //新的映射
  std::vector<MibResource> newResource;
  //设备类型-设备序号
  std::unordered_map<std::string, int> deviceIndexMap;
  int idResourceSize = idResources.size();
  for (int i = 0, n = mibResources.size(); i < n; ++i) {
    auto resource = mibResources[i];
    int j = 0;
    bool flag = false;
    while (j < idResourceSize) {
      if (resource.MIB_ID.Equal(idResources[j])) {
        resource.MIB_ID = idResources[j];
        if (resource.isDevice) {
          OidNode oidNode(resource.MIB_ID.OID, "0");
          deviceIndexMap[oidNode.getDeviceType()] = oidNode.getIndex();
        }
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
  // 解析新的resource并存入点表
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
  MibFile::AppendResource(tablePaths.defaultTablePath, newResource);
  baseResources.insert(baseResources.end(), newResource.begin(),
                       newResource.end());
  return baseResources;
}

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
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  for (int i = 0, n = resources.size(); i < n; i++) {
    //解析一个resource
    auto& mibResource = resources[i];
    m_ridOid[mibResource.resourceID] = mibResource.MIB_ID.OID;
    MibValue mibValue(mibResource.resourceID, mibResource.valueType,
                      mibResource.access);
    if (mibResource.isDevice) {
      mibValue.status = XbrotherStatus::Normal;
      mibValue.value = mibResource.deviceName;
    } else {
      mibValue.value = mibResource.access == "w"
                           ? mibArguments.unknownErrorValue  //只写测点
                           : mibArguments.defaultValue;      //可读测点
    }
    m_oidValueSnap[mibResource.MIB_ID.OID] = mibValue;
  }
  //静态资源
  MibValue sysValue(systemResource.second);
  m_oidValueSnap[systemResource.first] = sysValue;
}

}  // namespace xboard
}  // namespace xbrother