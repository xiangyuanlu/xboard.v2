#include "mib_manager.h"

#include <malloc.h>
#include <unistd.h>

#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/util/msg_manager.h"
#include "snmp_center.h"
namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;
using namespace util;
using defer = std::shared_ptr<void>;

MibManager::MibManager() : m_defaultOID(true), m_diyResourceOverdue(true), m_close(true) {}

MibManager::~MibManager() {
  m_close = true;
  m_noEmptyResource.notify_all();
}

//初始化参数
bool MibManager::Init(const std::shared_ptr<SnmpConf>& cfg) {
  m_cfg = cfg;
  return true;
}

/**
 * @brief 检查是否需要更新资源:

 * @param defaultRule 使用默认OID规则
 * @return
*********
 *以下场景需要更新全量资源 返回true：
 1 初始化时；
 2 切换了OID规则时；
 3 用户重新上传了自定义资源表时；
*********
 以下场景只需要更新静态资源 返回false：
 1 在使用默认规则时;
*********
 其他/默认 返回false
*********
 */
bool MibManager::CheckUpdate(bool defaultRule) {
  defer _{nullptr, [&](auto&&) { m_defaultOID = defaultRule; }};

  if (!defaultRule && m_diyResourceOverdue) return true;
  bool needFullUpdate = m_oidValueSnap.size() < 2 || m_defaultOID != defaultRule;
  if (!needFullUpdate && m_defaultOID) {
    UpdateStaticResource();
  }
  return needFullUpdate;
}

void MibManager::Update(const std::string& flag) {
  m_close = false;
  //如果每次全量更新的测点量很大，容易造成内存碎片
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  if (!SnmpCenter::GetInstance().UpdateResource(flag, m_defaultOID ? 3 : 4)) {
    // TODO:通知北向关闭
    return;
  }
  UpdateResouce(resource::SHRCenter::GetInstance().GetResource(), flag);
}

//让调用线程等待资源
void MibManager::WaitResource() {
  std::unique_lock<std::mutex> lock(m_mtxNoEmptyResource);
  m_noEmptyResource.wait(lock);
}

//清空资源并让所有等待资源的线程放弃等待
void MibManager::Flush() {
  Info("snmp MibManager clear and ignore resource");
  ResetResource();
  m_close = true;
  m_noEmptyResource.notify_all();
}

//处理Spotalue，来源于process,直接来源于SnmpCenter
//查找m_ridOid,有该测点才更新
void MibManager::ProcessSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                                  const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //设备
  auto deviceIt = m_ridOid.find(boardInfo->resource_id);
  //设备值类型全部视为INTEGER
  if (deviceIt != m_ridOid.end()) m_oidValueSnap[deviceIt->second].value = atoi(boardInfo->value.c_str());
  //测点
  for (auto& spotValue : *spotValues) {
    auto it = m_ridOid.find(spotValue.resource_id);
    if (it != m_ridOid.end()) {
      auto& mibSpot = m_oidValueSnap[it->second];
      //只读点不修改其值(为defaultValue)
      if (ValueAccess::VWrite == mibSpot.valueAccess) continue;
      switch (spotValue.status) {
        case XbrotherStatus::Normal:
          if (mibSpot.isInteger)
            mibSpot.value = atoi(spotValue.value.c_str());
          else
            mibSpot.value = spotValue.value;
          break;
        case XbrotherStatus::CommunicationError:
        case XbrotherStatus::StopCollect:
          mibSpot.value = m_cfg->argumentsConf.disconnectValue;
          break;
        default:
          mibSpot.value = m_cfg->argumentsConf.unknownErrorValue;
      }
    }
  }
}

bool MibManager::Empty() {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return m_oidValueSnap.empty();
}

//检查是否存在OID，并返回一个迭代器
bool MibManager::ExistOID(const std::string& oid, robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  valueIt = m_oidValueSnap.find(oid);
  return valueIt != m_oidValueSnap.end();
}

//获取可写测点的RID
bool MibManager::GetWriteRID(const std::string& oid, std::string& ridResult) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  auto oidValueIt = m_oidValueSnap.find(oid);
  if (oidValueIt != m_oidValueSnap.end()) {
    if (oidValueIt->second.valueAccess != ValueAccess::VRead) {
      ridResult = oidValueIt->second.resourceID;
      return true;
    }
  }
  return false;
}

//获取某个OID在MIB中下一个位置的迭代器
robin_hood::unordered_map<std::string, MibValue>::iterator MibManager::GetNextIt(const std::string& oid) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  auto it = m_oidValueSnap.find(oid);
  if (it != m_oidValueSnap.end() && (++it) != m_oidValueSnap.end()) {
    return it;
  }
  //不存在的oid next也应该指向第一个oid
  return m_oidValueSnap.begin();
}

//获取oid对应的value,需要在调用处保证存在oid(只写测点返回unknownErrorValue)
std::variant<int, std::string> MibManager::GetValue(
    const robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return valueIt->second.value;
}

//直接根据oid获取value，如果oid不存在则返回false
bool MibManager::GetValue(const std::string& oid, std::variant<int, std::string>& result) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  auto valueIt = m_oidValueSnap.find(oid);
  if (valueIt == m_oidValueSnap.end()) return false;
  result = valueIt->second.value;
  return true;
}

void MibManager::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  SetDefaultTableOverdue();
  if (m_close) return;
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    std::string rid = resource_ids->resource_id(i);
    //设备RID_XXX 一定是测点RID
    auto sidParten = rid + '_';
    std::size_t matchLen = sidParten.size();
    std::list<std::string> rids;
    //连带删除设备的测点
    for (auto it = m_ridOid.begin(); it != m_ridOid.end(); ++it) {
      if (it->first == rid || it->first.substr(0, matchLen) == sidParten) rids.push_back(it->first);
    }
    if (rids.empty()) continue;
    int sCount = 0;
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (auto todeleteRID : rids) {
      //删除O-V
      if (!m_oidValueSnap.erase(m_ridOid[todeleteRID])) {
        //不应该出现
        Error("snmp north remove OID:{} error", m_ridOid[todeleteRID]);
      }
      //删除R-O
      m_ridOid.erase(todeleteRID);
      sCount++;
    }
    std::string currentRule = m_defaultOID ? "default" : "diy";
    Info("snmp deleted {} resource with {} oid rule", sCount, currentRule);
  }
}

void MibManager::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {
  SetDefaultTableOverdue();
  if (m_close) return;
  auto ridVector = GetRIDFromResource(*resources);
  if (ridVector.empty()) return;
  //如果是更新设备编码，可能导致多个rid同时指向一个oid，将原来的r-o-v删除
  {
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (const auto& rid : ridVector) {
      //新增,跳过
      auto valueIt = m_ridOid.find(rid);
      if (valueIt == m_ridOid.end()) continue;
      //更新,删除原来的O-V
      if (!m_oidValueSnap.erase(valueIt->second)) {
        //不应该出现
        Error("snmp north remove original OID:{} error", m_ridOid[rid]);
      }
      //删除R-O
      m_ridOid.erase(rid);
    }
  }
  if (m_defaultOID) {
    ParseResource(*resources);
  } else {
    auto mapper = SnmpCenter::GetInstance().GetFileManager()->GetDIYMapper();
    if (mapper.empty()) {
      Error("snmp can not parse mapper from {}", SnmpCenter::GetInstance().GetFileManager()->GetDIYFilePath());
      return;
    }

    ParseResource(*resources, mapper);
  }
  m_noEmptyResource.notify_all();
}

void MibManager::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {
  //此入口不同于北向的RefreshOption接口，这能保证资源已经更新
  SetDefaultTableOverdue();
  Update();
}

//默认资源有更新，通知默认资源表已过期
void MibManager::SetDefaultTableOverdue() {
  const auto& fileManager = SnmpCenter::GetInstance().GetFileManager();
  fileManager->SetDefaultOverdue();
  fileManager->StopExport();
}

//更新所有资源
void MibManager::UpdateResouce(const nlohmann::json& resJson, const std::string& flag) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  auto withMsg = WithMsg(flag) && MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, ptrQueue);
  ProgressMsg msg;
  if (withMsg) {
    msg.set_status(MsgStatus::Loading);
  } else {
    Info("snmp UpdateResouce without process msg");
  }

  ResetResource();
  if (m_defaultOID) {
    if (withMsg) {
      msg.set_total(3);
      msg.set_current(2);
      msg.set_msg("正在解析资源");
      ptrQueue->Push(msg);

      msg.set_status(MsgStatus::Finished);
      msg.set_current(3);
    }
    bool parseRes = ParseResource(resJson);
    if (withMsg) {
      msg.set_msg(parseRes ? "应用默认规则开启成功!" : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }

  } else {
    if (withMsg) {
      msg.set_total(4);
      msg.set_current(2);
      msg.set_msg("正在加载自定义资源表");
      ptrQueue->Push(msg);
    }

    auto mapper = SnmpCenter::GetInstance().GetFileManager()->GetDIYMapper();
    auto mapperEmpty = mapper.empty();
    if (withMsg) {
      msg.set_current(3);
      if (mapperEmpty) {
        msg.set_status(MsgStatus::Finished);
        msg.set_msg("加载资源表意外失败,mib将被置空!");
        ptrQueue->Push(msg);
        MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
        return;
      }
      msg.set_msg("正在应用资源");
      ptrQueue->Push(msg);
      msg.set_status(MsgStatus::Finished);
      msg.set_current(4);
    } else {
      if (mapperEmpty) {
        Error("snmp can not parse mapper from {}", SnmpCenter::GetInstance().GetFileManager()->GetDIYFilePath());
        return;
      }
    }

    bool parseRes = ParseResource(resJson, mapper);
    if (withMsg) {
      msg.set_msg(parseRes ? "应用自定义规则开启成功!" : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }
  }
  UpdateStaticResource();
  m_noEmptyResource.notify_all();
  if (withMsg) {
    //加载完成，延时清除进度信息
    MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
  }
}

//更新静态资源
void MibManager::UpdateStaticResource() {
  int oidCount = 0;
  {
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (const auto& staticValue : SnmpCenter::GetInstance().GetStaticValueMap()->Content()) {
      m_oidValueSnap[staticValue.second.OID] = MibValue(staticValue.second.value);
      oidCount++;
    }
  }
  std::string defaultOIDStr = m_defaultOID ? "default" : "diy";
  Info("snmp update {} static resource with {} oid rule", oidCount, defaultOIDStr);
}

//使用默认规则解析设备、测点资源
bool MibManager::ParseResource(const nlohmann::json& resJson) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //考虑内存不足的问题,直接解析r-o-v
  auto mapper = SnmpCenter::GetInstance().GetFileManager()->GetDefaultMapper();
  bool updateMapper = false;
  int oidCount = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      const nlohmann::json& resourceGroup = resJson[i];
      const nlohmann::json& devicesArray = resourceGroup["devices"];
      const nlohmann::json& spotsArray = resourceGroup["spots"];
      std::string deviceType = resourceGroup["device_type"];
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
      for (std::size_t j = 0, count = devicesArray.size(); j < count; j++) {
        //解析设备
        const nlohmann::json& deviceBaseInfo = devicesArray[j];
        //根据设备编码确定OID,总是沿用已有的
        std::string device_id = deviceBaseInfo["device_id"];
        std::string oid;
        if (deviceMapper.find(device_id) != deviceMapper.end()) {
          oid = deviceMapper[device_id];
        } else {
          deviceIndex++;
          oid = OidNode::GetOIDFromDefault(deviceType, "0", deviceIndex);
          deviceMapper[device_id] = oid;
          addDeviceFlag = true;
        }

        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        MibValue mibValue((std::string)deviceBaseInfo["attributes"]["name"]);
        mibValue.resourceID = deviceResource_id;
        m_ridOid[deviceResource_id] = oid;
        m_oidValueSnap[oid] = mibValue;

        oidCount++;

        //解析该设备的一组测点
        for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
          const nlohmann::json& spotInfo = spotsArray[si];

          std::string sid = spotInfo["id"];
          oid = OidNode::GetOIDFromExist(oid, sid);
          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"], m_cfg->argumentsConf.defaultValue);
          spotMibValue.isInteger = isInteger;
          m_oidValueSnap[oid] = spotMibValue;

          oidCount++;
        }
      }
      //该类型的资源解析结束,检查是否需要更新映射表
      if (addDeviceFlag) {
        mapper[deviceType] = deviceMapper;
        updateMapper = true;
      }
    }
    //保存新增资源
    if (updateMapper) {
      SnmpCenter::GetInstance().GetFileManager()->SaveDefaultMapper(mapper);
    }
  } catch (const std::exception& e) {
    Error(
        "beyond recovery error:{} happend when parse resource from cmdb !"
        "remove the mapping file:{} and try to restart snmp north",
        e.what(), SnmpCenter::GetInstance().GetFileManager()->GetDefaultMapperPath());
    return false;
  }
  Info("snmp update {} resource with default oid rule", oidCount);
  return true;
}

//使用自定义规则解析设备、测点资源
bool MibManager::ParseResource(const nlohmann::json& resJson, DelegateRID2OIDMap& mapper) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  int oidCount = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      const nlohmann::json& resourceGroup = resJson[i];
      const nlohmann::json& devicesArray = resourceGroup["devices"];
      const nlohmann::json& spotsArray = resourceGroup["spots"];
      std::string deviceType = resourceGroup["device_type"];
      for (std::size_t j = 0, count = devicesArray.size(); j < count; j++) {
        //解析设备
        const nlohmann::json& deviceBaseInfo = devicesArray[j];
        std::string device_id = deviceBaseInfo["device_id"];
        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        std::pair<std::string, std::string> ridDelegate = {device_id, "0"};
        //也可以先查找再赋值,分场景效率不同
        std::string oid = mapper[ridDelegate];
        if (!oid.empty()) {
          MibValue mibValue((std::string)deviceBaseInfo["attributes"]["name"]);
          mibValue.resourceID = deviceResource_id;
          m_ridOid[deviceResource_id] = oid;
          m_oidValueSnap[oid] = mibValue;
          oidCount++;
        }

        //解析该设备的一组测点
        for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
          const nlohmann::json& spotInfo = spotsArray[si];

          std::string sid = spotInfo["id"];
          ridDelegate.second = sid;
          oid = mapper[ridDelegate];
          if (oid.empty()) continue;

          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"], m_cfg->argumentsConf.defaultValue);
          spotMibValue.isInteger = isInteger;
          m_oidValueSnap[oid] = spotMibValue;
          oidCount++;
        }
      }
    }
  } catch (const std::exception& e) {
    Error(
        "/r/n beyond recovery error:{} happend when parse resource from cmdb !"
        "mapping with diy table:{}, try to restart snmp north",
        e.what(), SnmpCenter::GetInstance().GetFileManager()->GetDIYFilePath());
    return false;
  }
  Info("snmp update {} resource with diy oid rule", oidCount);
  return true;
}
/**
 * @brief 获取一批更新的资源的rid,只会在单个更新时调用
 *
 * @param resJson 资源json
 * @return std::vector 资源RID数组
 */
std::vector<std::string> MibManager::GetRIDFromResource(const nlohmann::json& resJson) {
  std::vector<std::string> res;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //以设备类型分组的一组设备、测点
      auto& resourceGroup = resJson[i];
      auto& deviceList = resourceGroup["devices"];
      auto& spotList = resourceGroup["spots"];
      for (int j = 0, count = deviceList.size(); j < count; j++) {
        //设备RID
        std::string deviceResource_id = deviceList[j]["resource_id"];
        res.emplace_back(deviceResource_id);
        //解析该设备的一组测点
        for (int si = 0, sn = spotList.size(); si < sn; si++) {
          //测点
          std::string sid = spotList[si]["id"];
          std::string spotResource_id = deviceResource_id + '_' + sid;
          res.emplace_back(spotResource_id);
        }
      }
    }
  } catch (const std::exception& e) {
    Error("get resource_id from resource error:", e.what());
  }
  return res;
}

//重置所有资源
void MibManager::ResetResource() {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  m_ridOid.clear();
  m_oidValueSnap.clear();
}

//通过flag区分此次更新是否需要带进度信息
bool MibManager::WithMsg(const std::string& flag) { return flag == SNMP_EXPORT || flag == SNMP_START; }

}  // namespace xboard
}  // namespace xbrother