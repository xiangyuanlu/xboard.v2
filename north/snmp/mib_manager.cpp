#include "mib_manager.h"

#include <malloc.h>
#include <unistd.h>

#include <future>

#include "pkg/util/log/log.h"
#include "pkg/util/sys_util/x_instruction.h"
namespace xbrother {
namespace xboard {

using namespace util;

MibManager::MibManager()
    : m_defaultOID(true),
      m_close(false),
      m_latestFile(false),
      m_validExport(false) {}

MibManager::~MibManager() {
  m_close = true;
  m_noEmptyResource.notify_all();
  if (resourceThread.joinable()) resourceThread.join();
}

//初始化参数
bool MibManager::Init(const std::shared_ptr<SnmpConf>& cfg) {
  m_cfg = cfg;
  return true;
}

//是否需要全量更新
//外部可能经常调用updateOption,但只有初次调用或切换oid规则时才更新资源
bool MibManager::NeedUpdate(bool defaultRule) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return m_oidValueSnap.size() < 2 || m_defaultOID != defaultRule;
}

//初始化和更新时均会调用
bool MibManager::UpdateOption(bool defaultRule, const std::string& systemName) {
  //尚未上传自定义点表，不允许更新
  if (!defaultRule && !MibFile::Exist(m_cfg->tableConf.diyTablePath)) {
    Error("snmp try to switch to diy oid rule,but table: {} not found!",
          m_cfg->tableConf.diyTablePath);
    return false;
  }
  m_defaultOID = defaultRule;

  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  MibValue sysValue(systemName);
  m_oidValueSnap[m_cfg->staticOIDConf.systemName] = sysValue;

  return true;
}

/**
 * @brief 异步更新全量资源
 *
 * @param flag 使用默认值update时不添加进度信息
 */
void MibManager::AsyncUpdate(const std::string& flag) {
  if (WithMsg(flag)) {
    auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(flag);
    ProgressMsg msg;
    msg.set_current(0);
    msg.set_total(1);
    msg.set_status(MsgStatus::Loading);
    msg.set_msg("正在准备更新");
    msgQueue->Push(msg);
  }
  if (resourceThread.joinable()) resourceThread.join();
  std::thread th(&MibManager::Update, this, flag);
  resourceThread.swap(th);
}

//让调用线程等待资源
void MibManager::WaitResource() {
  std::unique_lock<std::mutex> lock(m_mtxNoEmptyResource);
  m_noEmptyResource.wait(lock);
}

//销毁所有文件动作并让所有等待线程放弃等待资源
void MibManager::IgnoreResource() {
  Info("snmp MibManager ignore resource");
  m_validExport = false;
  m_noEmptyResource.notify_all();
}

//检查是否需要重新导出点表
bool MibManager::CheckUpdateFile() {
  if (!m_latestFile) {
    if (!m_validExport && !m_close) {
      m_validExport = true;
      AddExportTask();
    }
    //正在导出资源表
    return true;
  }
  return false;
}

//校验自定义点表并更新
bool MibManager::CheckFileAndLoad(std::string& result) {
  int vaildRes = MibFile::Valid(m_cfg->tableConf.tempTablePath);
  malloc_trim(0);
  if (vaildRes == FileCode::Valid) {
    //成功，迁移文件
    std::lock_guard<std::mutex> locker(m_mtxDIYFile);
    std::string rmCmd = "mv " + m_cfg->tableConf.tempTablePath + " " +
                        m_cfg->tableConf.diyTablePath;
    system(rmCmd.c_str());
  } else {
    //失败，将临时文件删除
    unlink(m_cfg->tableConf.tempTablePath.c_str());
    result = MibFile::GetCodeMsg(vaildRes);
    result += " 该点表将不会生效";
    return false;
  }

  if (!m_defaultOID) {
    //校验成功后，如果当前是自定义OID，立即应用,异步
    AsyncUpdate();
  }
  return true;
}

//处理Spotalue，来源于process,直接来源于SnmpCenter
//查找m_ridOid,有该测点才更新
void MibManager::ProcessSpotValue(
    const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  for (int i = 0, n = spotValues->size(); i < n; ++i) {
    auto& spotValue = spotValues->at(i);
    auto it = m_ridOid.find(spotValue.resource_id);
    if (it != m_ridOid.end()) {
      m_oidValueSnap[it->second].status = spotValue.status;
      if (m_oidValueSnap[it->second].isInteger) {
        try {
          m_oidValueSnap[it->second].value = std::stoi(spotValue.value);
        } catch (...) {
          m_oidValueSnap[it->second].value = spotValue.value;
        }
      } else {
        m_oidValueSnap[it->second].value = spotValue.value;
      }
    }
  }
}

bool MibManager::Empty() {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return m_oidValueSnap.empty();
}

bool MibManager::ExistOID(const std::string& oid) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return m_oidValueSnap.find(oid) != m_oidValueSnap.end();
}

//检查是否存在OID，并返回一个迭代器
bool MibManager::ExistOID(
    const std::string& oid,
    robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  valueIt = m_oidValueSnap.find(oid);
  return valueIt != m_oidValueSnap.end();
}

//获取可写测点的RID
std::string MibManager::GetWriteRID(const std::string& oid) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  if (m_oidValueSnap.find(oid) != m_oidValueSnap.end()) {
    if (m_oidValueSnap[oid].valueAccess != ValueAccess::VRead) {
      return m_oidValueSnap[oid].resourceID;
    }
  }
  return m_cfg->argumentsConf.unknownRid;
}

//获取某个OID在MIB中下一个位置的迭代器
robin_hood::unordered_map<std::string, MibValue>::iterator
MibManager::GetNextIt(const std::string& oid) {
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

  switch (valueIt->second.status) {
    case XbrotherStatus::Normal: {
      return valueIt->second.valueAccess != ValueAccess::VWrite
                 ? valueIt->second.value
                 : m_cfg->argumentsConf.unknownErrorValue;
    }

    case XbrotherStatus::CommunicationError:
    case XbrotherStatus::StopCollect:
      return m_cfg->argumentsConf.disconnectValue;

    default:
      return m_cfg->argumentsConf.unknownErrorValue;
  }
}

void MibManager::OnDevicesDeleted(
    const std::shared_ptr<ResourceIDs>& resource_ids) {
  OnOverDue();
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    std::string rid = resource_ids->resource_id(i);
    //设备RID_XXX 一定是测点RID
    auto sidParten = rid + '_';
    std::size_t matchLen = sidParten.size();
    std::list<std::string> rids;
    //连带删除设备的测点
    for (auto it = m_ridOid.begin(); it != m_ridOid.end(); ++it) {
      if (it->first == rid || it->first.substr(0, matchLen) == sidParten)
        rids.push_back(it->first);
    }
    if (rids.empty()) continue;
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
}

void MibManager::OnDevicesUpdate(
    const std::shared_ptr<nlohmann::json>& resources) {
  OnOverDue();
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
    auto mapper = GetDIYMapper();
    malloc_trim(0);
    if (mapper.empty()) {
      Error("get diy mapper from {} error", m_cfg->tableConf.diyTablePath);
      return;
    }

    ParseResource(*resources, mapper);
  }
}

void MibManager::OnTemplatesUpdate(
    const std::shared_ptr<TemplateIDs>& templateIDs) {
  // api层先调北向的refreshOption接口，再调该OnTemplatesUpdate接口
  OnOverDue();
}

// cmdb中resource过期，等待更新
void MibManager::OnOverDue() {
  m_latestFile = false;
  m_validExport = false;
}

//全量更新资源，总是异步完成
void MibManager::Update(const std::string& flag) {
  {
    if (!ToughlyUpdateResource(flag, m_defaultOID ? 3 : 4)) {
      // TODO:通知北向关闭
      return;
    }
    UpdateResouce(resource::SHRCenter::GetInstance().GetResource(), flag);
  }
  malloc_trim(0);
}

//更新失败时重试，直到更新成功或超过最大尝试次数为止
bool MibManager::ToughlyUpdateResource(const std::string& flag, int totalStep) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  auto withMsg =
      WithMsg(flag) &&
      MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, ptrQueue);
  ProgressMsg msg;
  if (withMsg) {
    msg.set_status(MsgStatus::Loading);
    msg.set_total(totalStep);
    msg.set_current(1);
    msg.set_msg("正在更新资源");
    ptrQueue->Push(msg);
  }

  if (!resource::SHRCenter::GetInstance().UpdateResource()) {
    //该分支不应该出现，但在xweb接口处理紧张时可能需要
    int retry = 1;
    while (retry <= m_cfg->serviceConf.maxRepostNum ||
           m_cfg->serviceConf.maxRepostNum < 1) {
      if (withMsg) {
        char buffer[50];
        sprintf(buffer, "正在更新资源,重试次数 %d/%d", retry,
                m_cfg->serviceConf.maxRepostNum);
        msg.set_msg(buffer);
        ptrQueue->Push(msg);
      }

      std::this_thread::sleep_for(
          std::chrono::seconds(m_cfg->serviceConf.repostInterval));
      if (resource::SHRCenter::GetInstance().UpdateResource()) return true;
      Error("snmp update resource from cmdb error, retry {}/{}", retry,
            m_cfg->serviceConf.maxRepostNum);
      retry++;
    }
    //超过最大重试次数依然失败，日志和动画提示
    if (withMsg) {
      msg.set_status(MsgStatus::Disabled);
      msg.set_total(1);
      msg.set_current(1);
      msg.set_msg("更新失败!重启SNMP或可能会解决问题");
      ptrQueue->Push(msg);
      MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
    }

    Error(
        "snmp give up update resource after {} retry, you'd better restart it",
        retry);
    return false;
  }

  return true;
}

void MibManager::UpdateResouce(const nlohmann::json& resJson,
                               const std::string& flag) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  auto withMsg =
      WithMsg(flag) &&
      MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, ptrQueue);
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
      msg.set_msg(parseRes ? "资源应用成功!" : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }

  } else {
    if (withMsg) {
      msg.set_total(4);
      msg.set_current(2);
      msg.set_msg("正在加载资源表");
      ptrQueue->Push(msg);
    }

    auto mapper = GetDIYMapper();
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
        Error("get diy mapper from {} error", m_cfg->tableConf.diyTablePath);
        return;
      }
    }

    bool parseRes = ParseResource(resJson, mapper);
    if (withMsg) {
      msg.set_msg(parseRes ? "资源应用成功!" : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }
  }
  if (withMsg) {
    //加载完成，延时清除进度信息
    MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
  }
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
//设备的动态映射表,默认oid规则使用
nlohmann::json MibManager::GetDefaultMapper() {
  std::lock_guard<std::mutex> lock(m_mtxAllFile);
  return MibFile::GetDefaultMapper(m_cfg->tableConf.allTablePath);
}

//自定义点表导出的映射关系
delegateRID2OIDMap MibManager::GetDIYMapper() {
  std::lock_guard<std::mutex> lock(m_mtxDIYFile);
  return MibFile::GetDIYMapper(m_cfg->tableConf.diyTablePath);
}

void MibManager::SaveMapper(const nlohmann::json& mapper) {
  std::lock_guard<std::mutex> lock(m_mtxAllFile);
  return MibFile::SaveMapper(m_cfg->tableConf.allTablePath, mapper);
}

//异步准备文件
void MibManager::AddExportTask() {
  if (m_close || !m_validExport) return;
  auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(SNMP_EXPORT);
  ProgressMsg msg;
  msg.set_total(1);
  msg.set_current(0);
  msg.set_status(MsgStatus::Loading);
  msg.set_msg("等待更新文件");
  msgQueue->Push(msg);
  if (resourceThread.joinable()) resourceThread.join();
  std::thread th(&MibManager::ExportResource, this);
  resourceThread.swap(th);
}

void MibManager::ExportResource() {
  const std::string flag = SNMP_EXPORT;
  pthread_setname_np(pthread_self(), "snmp_export");
  do {
    const nlohmann::json& resJson =
        resource::SHRCenter::GetInstance().GetResource();
    if (!ToughlyUpdateResource(flag, 4) || m_close) break;

    uint32_t availableMem;
    if (util::GetSysAvailableMem(availableMem)) {
      //大致估计导出文件需要占用的内存，防止内存不足崩溃
      double needMem = 3.5 * ResourceCount(resJson);
      double available = 0.8 * availableMem;
      if (needMem > available) {
        Error("snmp check system memory: available~{}k, need~{}k", available,
              needMem);
        ProgressMsg msg;
        msg.set_total(1);
        msg.set_current(1);
        msg.set_status(MsgStatus::Disabled);
        msg.set_msg("系统可用内存不足！");
        MsgManager<ProgressMsg>::GetInstance().AddLastMsg(flag, msg);
        break;
      }
    } else {
      Error("snmp check system memory failed, system may not support it");
    }
    std::string sysNameValue;
    {
      std::lock_guard<std::shared_mutex> lock(m_mtxResource);
      sysNameValue = std::get<std::string>(
          m_oidValueSnap[m_cfg->staticOIDConf.systemName].value);
    }
    MibFile::SaveResource(m_cfg->tableConf.defaultTablePath,
                          m_cfg->tableConf.allTablePath, m_validExport, resJson,
                          {m_cfg->staticOIDConf.systemName, sysNameValue});
    MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
    if (m_validExport) m_latestFile = true;
  } while (0);

  malloc_trim(0);
  m_validExport = false;
}

bool MibManager::ParseResource(const nlohmann::json& resJson) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //考虑内存不足的问题,直接解析r-o-v
  auto mapper = GetDefaultMapper();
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

          std::string sid = spotInfo["map_ids"];
          oid = OidNode::GetOIDFromExist(oid, sid);
          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"],
                                m_cfg->argumentsConf.defaultValue);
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
      SaveMapper(mapper);
    }
  } catch (const std::exception& e) {
    Error(
        "beyond recovery error:{} happend when parse resource from cmdb !"
        "remove the mapping file in:{} and try to restart snmp north",
        e.what(), m_cfg->tableConf.allTablePath);
    return false;
  }
  m_noEmptyResource.notify_all();
  Info("snmp update {} resource with default oid rule", oidCount);
  return true;
}

bool MibManager::ParseResource(const nlohmann::json& resJson,
                               delegateRID2OIDMap& mapper) {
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
        std::pair<std::string, std::string> ridDelegate = {device_id, ""};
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

          std::string sid = spotInfo["map_ids"];
          ridDelegate.second = sid;
          oid = mapper[ridDelegate];
          if (oid.empty()) continue;

          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"],
                                m_cfg->argumentsConf.defaultValue);
          spotMibValue.isInteger = isInteger;
          m_oidValueSnap[oid] = spotMibValue;
          oidCount++;
        }
      }
    }
  } catch (const std::exception& e) {
    Error(
        "/r/n beyond recovery error:{} happend when parse resource from cmdb !"
        "mapping with diy table in:{}, try to restart snmp north",
        e.what(), m_cfg->tableConf.diyTablePath);
    return false;
  }
  m_noEmptyResource.notify_all();
  Info("snmp update {} resource with diy oid rule", oidCount);
  return true;
}
/**
 * @brief 获取一批更新的资源的rid,只会在单个更新时调用
 *
 * @param resJson 资源json
 * @return std::vector 资源RID数组
 */
std::vector<std::string> MibManager::GetRIDFromResource(
    const nlohmann::json& resJson) {
  std::vector<std::string> res;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //设备类型
      auto& resourceGroup = resJson[i];
      for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
        //设备
        auto& deviceBaseInfo = resourceGroup[j];
        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        res.emplace_back(deviceResource_id);
        //解析该设备的一组测点
        auto& spotArrayJson = resourceGroup[0]["data"];
        for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
          //测点
          std::string sid = spotArrayJson[si]["map_ids"];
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

//获取资源（设备+测点）数量
uint32_t MibManager::ResourceCount(const nlohmann::json& resJson) {
  uint32_t res = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //设备类型
      const nlohmann::json& resourceGroup = resJson[i];
      //设备数+设备数*测点数
      res += ((int)resourceGroup["spot_count"] + 1) *
             ((int)resourceGroup["device_count"] - 1);
    }
  } catch (const std::exception& e) {
    Error("get ResourceCount from resource error:", e.what());
  }
  return res;
}

//重置资源，不清除静态资源
void MibManager::ResetResource() {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  // 备份静态资源
  auto sysValue = m_oidValueSnap[m_cfg->staticOIDConf.systemName];
  //重置所有资源
  m_ridOid.clear();
  m_oidValueSnap.clear();

  m_oidValueSnap[m_cfg->staticOIDConf.systemName] = sysValue;
}

//通过flag区分此次更新是否需要带进度信息
bool MibManager::WithMsg(const std::string& flag) {
  return flag == SNMP_EXPORT || flag == SNMP_START;
}

}  // namespace xboard
}  // namespace xbrother