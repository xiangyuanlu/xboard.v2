#include "mib_manager.h"

#include <malloc.h>
#include <unistd.h>

#include <future>

#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

MibManager::MibManager()
    : m_defaultOID(true),
      m_close(false),
      m_latestFile(false),
      m_validExport(false) {}

MibManager::~MibManager() {
  m_close = true;
  m_overDueFile.notify_all();
  m_noEmptyResource.notify_all();
  if (m_fileThread.joinable()) m_fileThread.join();
}

//初始化参数
bool MibManager::Init(const std::shared_ptr<SnmpConf>& cfg) {
  m_cfg = cfg;
  std::thread th(&MibManager::ReloadLoop, this);
  m_fileThread.swap(th);
  return true;
}

//是否需要全量更新
//外部可能经常调用updateOption,但只有初次调用或切换oid规则时才更新资源
bool MibManager::NeedUpdate(bool defaultRule) {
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

  MibValue sysValue(systemName);
  m_oidValueSnap[m_cfg->staticOIDConf.systemName] = sysValue;

  return true;
}

//主动更新资源，不等待返回
bool MibManager::Update(std::string flag) {
  auto ptrQueue = std::make_shared<CBlockQueue<ProgressMsg>>();
  MsgManager<ProgressMsg>::GetInstance().AddQueue("load", ptrQueue);
  ProgressMsg msg;
  msg.set_id("load");
  msg.set_total(m_defaultOID ? 3 : 4);
  msg.set_current(1);
  msg.set_status(1);
  msg.set_msg("正在更新资源");
  ptrQueue->Push(msg);
  return SharedResourceManager::GetInstance().UpdateResource(flag);
}

//让调用线程等待资源
void MibManager::WaitResource() {
  std::unique_lock<std::mutex> lock(m_mtxNoEmptyResource);
  m_noEmptyResource.wait(lock);
}

//让所有等待线程放弃等待资源
void MibManager::IgnoreResource() { m_noEmptyResource.notify_all(); }

//检查是否需要重新导出点表
bool MibManager::CheckUpdateFile() {
  if (!m_latestFile) {
    if (!m_validExport) {
      m_validExport = true;
      m_overDueFile.notify_one();
    }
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
    std::string rmCmd = "mv " + m_cfg->tableConf.tempTablePath + " " +
                        m_cfg->tableConf.diyTablePath;
    system(rmCmd.c_str());
  } else {
    //失败，将临时文件删除
    unlink(m_cfg->tableConf.tempTablePath.c_str());
    result = MibFile::GetCodeMsg(vaildRes);
    return false;
  }

  if (!m_defaultOID) {
    //校验成功后，如果当前是自定义OID，立即应用,异步
    return Update();
  }
  return true;
}

// cmdb中resource部分更新，可能是新增也可能是更新
void MibManager::OnPostResource(const std::string& str) {
  SharedResourceManager::GetInstance().SetOverDue();
  m_latestFile = false;

  nlohmann::json resJson;
  try {
    resJson = nlohmann::json::parse(str);
  } catch (const std::exception& e) {
    Error("format resource when device changed error:{}", e.what());
    return;
  }

  auto ridVector = GetRIDFromResource(resJson);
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
    ParseResource(resJson);
  } else {
    std::unordered_map<std::pair<std::string, std::string>, std::string,
                       hash_pair>
        mapper;
    auto res = MibFile::BuildMapper(m_cfg->tableConf.diyTablePath, mapper);
    malloc_trim(0);
    if (!res) {
      Error("get diy mapper from {} error", m_cfg->tableConf.diyTablePath);
      return;
    }

    ParseResource(resJson, mapper);
  }
}

void MibManager::OnDeviceDeleted(const std::string& rid) {
  SharedResourceManager::GetInstance().SetOverDue();
  m_latestFile = false;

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

//处理Spotalue，来源于process,直接来源于SnmpCenter
//查找m_ridOid,有该测点才更新
void MibManager::ProcessSpotValue(
    const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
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
    std::unordered_map<std::string, MibValue>::iterator& valueIt) {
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
std::unordered_map<std::string, MibValue>::iterator MibManager::GetNextIt(
    const std::string& oid) {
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
    const std::unordered_map<std::string, MibValue>::iterator& valueIt) {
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

// cmdb中resource全量更新
void MibManager::OnUpdate(const nlohmann::json& resJson,
                          const std::string& flag) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  ProgressMsg msg;
  msg.set_status(1);

  std::string updateID = "load";
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(updateID, ptrQueue)) {
    //队列不存在，一般不会出现
    Error("unrecognizable update flag when get msg queue!");
    return;
  }
  msg.set_id(updateID);

  ResetResource();

  if (m_defaultOID) {
    msg.set_total(3);
    msg.set_current(2);
    msg.set_msg("正在解析资源");
    ptrQueue->Push(msg);

    msg.set_status(2);
    msg.set_current(3);
    if (ParseResource(resJson)) {
      msg.set_msg("资源应用成功!");
    } else {
      msg.set_msg("资源解析失败,mib将被置空!");
    }
    ptrQueue->Push(msg);
  } else {
    std::unordered_map<std::pair<std::string, std::string>, std::string,
                       hash_pair>
        mapper;
    msg.set_total(4);
    msg.set_current(2);
    msg.set_msg("正在加载资源表");
    ptrQueue->Push(msg);

    bool ret;
    {
      std::lock_guard<std::mutex> locker(m_mtxDIYFile);
      ret = MibFile::BuildMapper(m_cfg->tableConf.diyTablePath, mapper);
      malloc_trim(0);
    }

    msg.set_current(3);
    if (!ret) {
      Error("get diy mapper from {} error", m_cfg->tableConf.diyTablePath);
      msg.set_status(2);
      msg.set_msg("加载资源表意外失败,mib将被置空!");
      ptrQueue->Push(msg);
      MsgManager<ProgressMsg>::GetInstance().Remove(updateID, false);
      return;
    }
    msg.set_msg("正在应用资源");
    ptrQueue->Push(msg);
    msg.set_status(2);
    msg.set_current(4);

    if (ParseResource(resJson, mapper)) {
      msg.set_msg("资源应用成功!");
    } else {
      msg.set_msg("资源解析失败,mib将被置空!");
    }
    ptrQueue->Push(msg);
  }
  //加载完成，延时清除进度信息
  MsgManager<ProgressMsg>::GetInstance().Remove(updateID, false);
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
nlohmann::json MibManager::GetMapper() {
  nlohmann::json res;
  if (MibFile::Exist(m_cfg->tableConf.allTablePath)) {
    std::lock_guard<std::mutex> lock(m_mtxAllFile);
    std::ifstream ifStream(m_cfg->tableConf.allTablePath);
    try {
      res = nlohmann::json::parse(ifStream);
    } catch (const std::exception& e) {
      Error("GetMappingTable from exist error:{}", e.what());
    }
    ifStream.close();
  }
  return res;
}

void MibManager::SaveMapper(const nlohmann::json& mapper) {
  auto res = mapper.dump();
  std::lock_guard<std::mutex> lock(m_mtxAllFile);
  std::ofstream ofStream(m_cfg->tableConf.allTablePath);
  ofStream.write(res.c_str(), res.size());
  ofStream.close();
}

//将导出文件的操作放在单独的循环线程中去操作，保证及时回收内存
void MibManager::ReloadLoop() {
  pthread_setname_np(pthread_self(), "snmp_file");
  while (!m_close) {
    {
      std::unique_lock<std::mutex> locker(m_mtxDefaultFile);
      m_overDueFile.wait(locker);
    }
    if (m_close) break;
    if (m_validExport) ExportResource();
    //在多线程环境下重新导表操作造成大量内存碎片，迫不得已使用
    malloc_trim(0);
  }
}

void MibManager::ExportResource(const std::string& flag) {
  auto ptrQueue = std::make_shared<CBlockQueue<ProgressMsg>>();

  ProgressMsg msg;
  // 1更新资源 2加载资源 3保存资源 4导出点表
  msg.set_total(4);
  msg.set_current(1);
  msg.set_status(1);
  msg.set_msg("正在更新资源");
  ptrQueue->Push(msg);

  MsgManager<ProgressMsg>::GetInstance().AddQueue(flag, ptrQueue);

  MibFile::SaveResource(
      m_cfg->tableConf.defaultTablePath, flag,
      SharedResourceManager::GetInstance().GetResource(), GetMapper(),
      {m_cfg->staticOIDConf.systemName,
       std::get<std::string>(
           m_oidValueSnap[m_cfg->staticOIDConf.systemName].value)});
  MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);

  //必须先置为最新文件再置导出为false
  m_latestFile = true;
  m_validExport = false;
}

bool MibManager::ParseResource(const nlohmann::json& resJson) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //考虑内存不足的问题,直接解析r-o-v
  auto mapper = GetMapper();
  bool updateMapper = false;
  int oidCount = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      auto& resourceGroup = resJson[i];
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
        auto& spotArrayJson = resourceGroup[0]["data"];
        for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
          auto& spotInfo = spotArrayJson[si];

          std::string sid = spotInfo["map_ids"];
          oid = OidNode::GetOIDFromExist(oid, sid);
          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"]);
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
    //子线程去保存资源
    if (updateMapper) {
      std::thread save_thread(&MibManager::SaveMapper, this, mapper);
      //最好是detach的，否则难以回收线程资源
      save_thread.detach();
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

bool MibManager::ParseResource(
    const nlohmann::json& resJson,
    std::unordered_map<std::pair<std::string, std::string>, std::string,
                       hash_pair>& mapper) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  int oidCount = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      // cmdb中如果有该设备类型,至少有一组测点和一个设备
      auto& resourceGroup = resJson[i];
      std::string deviceType = resourceGroup[0]["device_type"];
      for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
        //解析设备
        auto& deviceBaseInfo = resourceGroup[j];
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
        auto& spotArrayJson = resourceGroup[0]["data"];
        for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
          auto& spotInfo = spotArrayJson[si];

          std::string sid = spotInfo["map_ids"];
          ridDelegate.second = sid;
          oid = mapper[ridDelegate];
          if (oid.empty()) continue;

          std::string spotResource_id = deviceResource_id + '_' + sid;
          m_ridOid[spotResource_id] = oid;

          std::string valueType = spotInfo["value_type"];
          bool isInteger = valueType[0] == 'i';
          MibValue spotMibValue(spotResource_id, spotInfo["access"]);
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

}  // namespace xboard
}  // namespace xbrother