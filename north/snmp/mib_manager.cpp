//已知缺陷：使用rapidjson，如果数据格式错误将直接导致断言失败崩溃
// TODO:考虑使用<nlohmann/json.hpp>库替换
// sheet.row(i).values().clear()实际上并不会真正删除行，重新读点表会读到空行
#include "mib_manager.h"

#include <unistd.h>

#include <OpenXLSX.hpp>

#include "mib_file.h"
#include "pkg/util/log/log.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
namespace xbrother {
namespace xboard {

MibManager::MibManager() { defaultOID = true; }

// TODO:将初始化R-O-V分离
bool MibManager::Init() {
  //加载配置
  std::string cfgFilePath =
      "/home/xbrother/projects/xboard.v2/X86_DEBUG/config/north_snmp.json";
  if (access(cfgFilePath.c_str(), F_OK) != 0)
    cfgFilePath = "/home/xbrother/app/xboard.v2/config/north_snmp.json";
  if (access(cfgFilePath.c_str(), F_OK) != 0) return false;
  cfg = std::make_unique<SnmpConf>();
  xpack::json::decode_file(cfgFilePath, *cfg);
  //观察资源
  SharedResourceManager::GetInstance().Attach(GetInstance());
  //防止总表被人更改
  if (!MibFile::Valid(cfg->tableConf.defaultTablePath)) {
    Info(
        "snmp north rebuild default table because the previous in:{} "
        "invalid, you should never edit it!",
        cfg->tableConf.defaultTablePath);
    MibFile::WriteEmptyExcel(cfg->tableConf.defaultTablePath);
  }
  return true;
}
//初始化和更新时均会调用
bool MibManager::UpdateRule(bool defaultRule) {
  if (!defaultRule && !MibFile::Exist(cfg->tableConf.diyTablePath))
    return false;
  defaultOID = defaultRule;
  return Update();
}
//主动更新资源,同步更新
bool MibManager::Update() {
  SharedResourceManager::GetInstance().UpdateResource(false);
  return true;
}

//应该避免频繁地加载、释放资源
void MibManager::FreeResource() {
  m_ridOid.clear();
  m_oidValueSnap.clear();
}

std::string MibManager::GetExportFilePath(const std::string& params) {
  bool defaultOIDRule = params == "default";
  if (defaultOIDRule) {
    Update();
    return cfg->tableConf.tempTablePath;
  }
  return cfg->tableConf.diyTablePath;
}

bool MibManager::CheckFileAndLoad() {
  if (!MibFile::Valid(cfg->tableConf.tempTablePath)) return false;
  std::string mvCmd =
      "mv " + cfg->tableConf.tempTablePath + " " + cfg->tableConf.diyTablePath;
  system(mvCmd.c_str());
  if (defaultOID) return true;
  //校验成功后，如果是自定义OID，立即应用
  return Update();
}

void MibManager::OnDeviceAdded(std::string params) {}
void MibManager::OnDeviceDeleted(const std::string& rid) {
  std::size_t matchLen = rid.size();
  std::list<std::string> rids;
  //连带删除设备的测点
  for (auto it = m_ridOid.begin(); it != m_ridOid.end(); ++it) {
    if (it->first.substr(0, matchLen) == rid) rids.push_back(it->first);
  }
  if (rids.empty()) return;
  for (auto todeleteRID : rids) {
    if (!m_oidValueSnap.erase(m_ridOid[todeleteRID])) {
      //不应该出现
      Error("snmp north remove OID:{} error", m_ridOid[todeleteRID]);
    }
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
  return cfg->argumentsConf.unknownRid;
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
    return cfg->argumentsConf.disconnectValue.c_str();
  } else if (m_oidValueSnap[oid].status != XbrotherStatus::Normal) {
    return cfg->argumentsConf.unknownErrorValue.c_str();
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
    std::string filePath = defaultOID ? cfg->tableConf.defaultTablePath
                                      : cfg->tableConf.diyTablePath;
    if (MibFile::BuildResource(filePath, idResources)) {
      resources = defaultOID ? MergeDefaultResource(resources, idResources)
                             : MergeDIYResource(resources, idResources);
      FreeResource();
      ParseResource(resources);
      if (defaultOID) {
        MibFile::SaveResource(cfg->tableConf.tempTablePath, resources);
      }
    } else {
      Error("parse resource from {} error", filePath);
    }
  }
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

    //解析token，即一个resource的json
    try {
      MibResource resource;
      rapidjson::Document tokenJson;
      tokenJson.Parse(token.c_str());
      // parentID = tokenJson["parent_id"].GetString();
      // attributes字段是一个json的字符串
      rapidjson::Document attrJson;
      attrJson.Parse(tokenJson["attributes"].GetString());
      if (attrJson.HasMember("device_type")) {
        //是一个设备,默认是测点
        resource.isDevice = true;
        resource.resourceID = tokenJson["resource_id"].GetString();
        resource.deviceName = resource.spotName = attrJson["name"].GetString();
        resource.MIB_ID.deviceID = tokenJson["device_id"].GetString();
        resource.MIB_ID.spotID = "0";
        resource.deviceType = attrJson["device_type"].GetString();
        // TODO过滤不需要的通信参数
        resource.transferParams = attrJson["transfer"].GetString();
      } else {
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
      }
      resVector.emplace_back(resource);
    } catch (const std::exception& e) {
      Error("parse resource: {} from cmdb error:{}", token, e.what());
      continue;
    };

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
  int idResourceSize = idResources.size() - 1;
  for (int i = 0, n = mibResources.size(); i < n; ++i) {
    auto resource = mibResources[i];
    int j = 0;
    bool flag = false;
    while (j < idResourceSize) {
      if (resource.MIB_ID.Equal(idResources[j])) {
        resource.MIB_ID = idResources[j];
        OidNode oidNode(resource.MIB_ID.OID,
                        OidNode::ConvertIDStyle(resource.MIB_ID.spotID, '.'));
        deviceIndexMap[oidNode.getDeviceType()] = oidNode.getIndex();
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
  // 解析新的resource并存入点表
  for (int i = 0, n = newResource.size(); i < n; i++) {
    auto deviceType = newResource[i].deviceType;
    if (newResource[i].isDevice) {
      if (deviceIndexMap.find(deviceType) == deviceIndexMap.end()) {
        deviceIndexMap[deviceType] = 1;
      } else {
        deviceIndexMap[deviceType]++;
      }
    }
    newResource[i].deviceIndex = deviceIndexMap[deviceType];
    auto p_sid = OidNode::ConvertIDStyle(newResource[i].MIB_ID.spotID, '.');
    newResource[i].MIB_ID.OID =
        OidNode(deviceType, newResource[i].deviceIndex, p_sid).getOID();
  }
  MibFile::AppendResource(cfg->tableConf.defaultTablePath, newResource);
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
  for (int i = idResources.size() - 1; i > 0; --i) {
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
      mibValue.value = mibResource.deviceName;
    } else {
      mibValue.value = mibResource.access == "w"
                           ? cfg->argumentsConf.unknownErrorValue  //只写测点
                           : cfg->argumentsConf.defaultValue;  //可读测点
    }
    m_oidValueSnap[mibResource.MIB_ID.OID] = mibValue;
  }
}

}  // namespace xboard
}  // namespace xbrother