#include "reg_manager.h"

#include <malloc.h>
#include <unistd.h>

#include "internal/pkg/proto/common/common.pb.h"
#include "modbus/inc/common/modbus-private.h"
#include "modbus_center.h"
#include "pkg/util/msg_manager.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;
using namespace util;
using defer = std::shared_ptr<void>;

RegManager::RegManager()
    : m_defaultReg(true),
      m_diyResourceOverdue(true),
      m_close(true),
      m_nextReg(0) {}

RegManager::~RegManager() {
  m_close = true;
  m_noEmptyResource.notify_all();
}

//初始化参数
bool RegManager::Init(const std::shared_ptr<ModbusConf>& cfg) {
  m_cfg = cfg;
  return true;
}

/**
 * @brief 检查是否需要更新资源:

 * @param defaultRule 使用默认REG规则
 * @return
*********
 *以下场景需要更新全量资源 返回true：
 1 初始化时；
 2 切换了REG规则时；
 3 用户重新上传了自定义资源表时；
*********
 以下场景只需要更新静态资源 返回false：
 1 在使用默认规则时;
*********
 其他/默认 返回false
*********
 */
bool RegManager::CheckUpdate(bool defaultRule) {
  defer _{nullptr, [&](auto&&) { m_defaultReg = defaultRule; }};

  if (!defaultRule && m_diyResourceOverdue.load()) return true;
  bool needFullUpdate =
      m_regValueSnap.size() < 1 || m_defaultReg != defaultRule;

  return needFullUpdate;
}

void RegManager::Update(const std::string& flag) {
  m_close = false;
  //如果每次全量更新的测点量很大，容易造成内存碎片
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  if (!ModbusCenter::GetInstance().UpdateResource(flag, m_defaultReg ? 3 : 4)) {
    // TODO:通知北向关闭
    return;
  }
  UpdateResouce(resource::SHRCenter::GetInstance().GetResource(), flag);
}

//让调用线程等待资源
void RegManager::WaitResource() {
  std::unique_lock<std::mutex> lock(m_mtxNoEmptyResource);
  m_noEmptyResource.wait(lock);
}

//清空资源并让所有等待资源的线程放弃等待
void RegManager::Flush() {
  Info("modbus RegManager clear and ignore resource");
  ResetResource();
  m_close = true;
  m_noEmptyResource.notify_all();
}

//处理Spotalue，来源于process,直接来源于ModbusCenter
//查找m_ridReg,有该测点才更新
void RegManager::ProcessSpotValue(
    const std::shared_ptr<SpotValue>& boardInfo,
    const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //设备
  auto deviceIt = m_ridReg.find(boardInfo->resource_id);
  //设备值类型全部视为INTEGER
  if (deviceIt != m_ridReg.end()) {
    m_regValueSnap[deviceIt->second->address].value = boardInfo->value;
    Info("reg {} ----> value {}, code {}", deviceIt->second->address,
         std::stoi(boardInfo->value),
         m_regValueSnap[deviceIt->second->address].funcCode);
  }
  //测点
  for (auto& spotValue : *spotValues) {
    auto it = m_ridReg.find(spotValue.resource_id);
    if (it != m_ridReg.end()) {
      auto& regSpot = m_regValueSnap[it->second->address];
      //只读点不修改其值(为defaultValue)
      if (ValueAccess::VWrite == regSpot.valueAccess) continue;
      switch (spotValue.status) {
        case XbrotherStatus::Normal:
          regSpot.value = spotValue.value;
          Info("reg {} ----> value {}, code {}", it->second->address,
               regSpot.value, regSpot.funcCode);
          break;
        case XbrotherStatus::CommunicationError:
        case XbrotherStatus::StopCollect:
          regSpot.value = m_cfg->argumentsConf.disconnectValue;
          break;
        default:
          regSpot.value = m_cfg->argumentsConf.unknownErrorValue;
      }
    }
  }
}

bool RegManager::Empty() {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return m_regValueSnap.empty();
}

//检查是否存在REG，并返回一个迭代器
bool RegManager::ExistREG(uint16_t reg, RegValueSnap::iterator& valueIt) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  for (auto it = m_regValueSnap.begin(); it != m_regValueSnap.end(); ++it) {
    if (it->first == reg) {
      valueIt = it;
      return true;
    }
  }
  return false;
}

//获取可写测点的RID
bool RegManager::GetWriteRID(uint16_t reg, std::string& ridResult) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  auto regValueIt = m_regValueSnap.begin();
  for (; regValueIt != m_regValueSnap.end(); ++regValueIt) {
    if ((regValueIt->first == reg) &&
        (regValueIt->second.valueAccess != ValueAccess::VRead)) {
      ridResult = regValueIt->second.resourceID;
      return true;
    }
  }
  return false;
}

//获取某个REG在modbus中下一个位置的迭代器
RegManager::RegValueSnap::iterator RegManager::GetNextIt(uint16_t reg) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  for (auto it = m_regValueSnap.begin(); it != m_regValueSnap.end(); ++it) {
    if (it->first == reg) {
      return it;
    }
  }
  //不存在的reg next也应该指向第一个reg
  return m_regValueSnap.begin();
}

//获取reg对应的value,需要在调用处保证存在reg(只写测点返回unknownErrorValue)
std::variant<int, std::string> RegManager::GetValue(
    const std::unordered_map<std::string, RegValue>::iterator& valueIt) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  return valueIt->second.value;
}

bool RegManager::GetValue(uint16_t reg, uint8_t code, RegValue& val) {
  std::shared_lock<std::shared_mutex> lock(m_mtxResource);
  auto valueIt = m_regValueSnap.find(reg);
  if (valueIt == m_regValueSnap.end()) {
    Error("not found reg address {}", reg);
    return false;
  }

  if (valueIt->second.funcCode != code) {
    Error("founction second code mismatched {} to {}, reg {}, first code {}",
          valueIt->second.funcCode, code, reg, valueIt->first);
    return false;
  }
  val = valueIt->second;

  return true;
}

void RegManager::OnDevicesDeleted(
    const std::shared_ptr<ResourceIDs>& resource_ids) {
  SetDefaultTableOverdue();
  if (m_close.load()) return;
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    std::string rid = resource_ids->resource_id(i);
    //设备RID_XXX 一定是测点RID
    auto sidParten = rid + '_';
    std::size_t matchLen = sidParten.size();
    std::list<std::string> rids;
    //连带删除设备的测点
    for (auto it = m_ridReg.begin(); it != m_ridReg.end(); ++it) {
      if (it->first == rid || it->first.substr(0, matchLen) == sidParten)
        rids.push_back(it->first);
    }
    if (rids.empty()) continue;
    int sCount = 0;
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (auto todeleteRID : rids) {
      //删除O-V
      m_regValueSnap.erase(m_ridReg[todeleteRID]->address);
      //删除R-O
      m_ridReg.erase(todeleteRID);

      ++sCount;
    }
    std::string currentRule = m_defaultReg ? "default" : "diy";
    Info("modbus deleted {} resource with {} reg rule", sCount, currentRule);
  }
}

void RegManager::OnDevicesUpdate(
    const std::shared_ptr<nlohmann::json>& resources) {
  SetDefaultTableOverdue();
  if (m_close.load()) return;

  Info("device to be upated, device: {}.", resources->dump());
  auto ridVector = GetRIDFromResource(*resources);
  if (ridVector.empty()) {
    Error("No DI/DO AI/AO resource");
    return;
  }
  //如果是更新设备编码，可能导致多个rid同时指向一个reg，将原来的r-o-v删除
  {
    std::lock_guard<std::shared_mutex> lock(m_mtxResource);
    for (const auto& rid : ridVector) {
      //新增,跳过
      auto valueIt = m_ridReg.find(rid);
      if (valueIt == m_ridReg.end()) continue;
      //更新,删除原来的O-V_
      if (!m_regValueSnap.erase(valueIt->second->address)) {
        //不应该出现
        Error("modbus north remove original REG:{} error",
              m_ridReg[rid]->address);
      }
      //删除R-O
      m_ridReg.erase(rid);
    }
  }

  if (m_defaultReg.load()) {
    ParseResource(*resources);
  } else {
    auto mapper = ModbusCenter::GetInstance().GetFileManager()->GetDIYMapper();
    if (mapper.empty()) {
      Error("modbus can not parse mapper from {}",
            ModbusCenter::GetInstance().GetFileManager()->GetDIYFilePath());
      return;
    }

    ParseResource(*resources, mapper);
  }
  m_noEmptyResource.notify_all();
}

void RegManager::OnTemplatesUpdate(
    const std::shared_ptr<TemplateIDs>& templateIDs) {
  //此入口不同于北向的RefreshOption接口，这能保证资源已经更新
  SetDefaultTableOverdue();
  Update();
}

//默认资源有更新，通知默认资源表已过期
void RegManager::SetDefaultTableOverdue() {
  const auto& fileManager = ModbusCenter::GetInstance().GetFileManager();
  fileManager->SetDefaultOverdue();
  fileManager->StopExport();
}

//更新所有资源
void RegManager::UpdateResouce(const nlohmann::json& resJson,
                               const std::string& flag) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  auto withMsg =
      WithMsg(flag) &&
      MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, ptrQueue);
  ProgressMsg msg;
  if (withMsg) {
    msg.set_status(MsgStatus::Loading);
  } else {
    Info("modbus UpdateResouce without process msg");
  }

  ResetResource();
  if (m_defaultReg) {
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
      msg.set_msg(parseRes ? "应用默认规则开启成功!"
                           : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }

  } else {
    if (withMsg) {
      msg.set_total(4);
      msg.set_current(2);
      msg.set_msg("正在加载自定义资源表");
      ptrQueue->Push(msg);
    }

    auto mapper = ModbusCenter::GetInstance().GetFileManager()->GetDIYMapper();
    auto mapperEmpty = mapper.empty();
    if (withMsg) {
      msg.set_current(3);
      if (mapperEmpty) {
        msg.set_status(MsgStatus::Finished);
        msg.set_msg("加载资源表意外失败,modbus 寄存器将被置空!");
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
        Error("modbus can not parse mapper from {}",
              ModbusCenter::GetInstance().GetFileManager()->GetDIYFilePath());
        return;
      }
    }

    bool parseRes = ParseResource(resJson, mapper);
    if (withMsg) {
      msg.set_msg(parseRes ? "应用自定义规则开启成功!"
                           : "资源解析失败,mib将被置空!");
      ptrQueue->Push(msg);
    }
  }
  m_noEmptyResource.notify_all();
  if (withMsg) {
    //加载完成，延时清除进度信息
    MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
  }
}

//使用默认规则解析设备、测点资源
bool RegManager::ParseResource(const nlohmann::json& resJson) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  //考虑内存不足的问题,直接解析r-o-v
  auto mapper =
      ModbusCenter::GetInstance().GetFileManager()->GetDefaultMapper();
  if (mapper.find("reg_max") != mapper.end()) {
    std::string maxReg = mapper["reg_max"];
    m_nextReg = std::stoi(maxReg);
  }
  bool updateMapper = false;
  int regCount = 0;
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
        // 默认规则下，只获取板载IO设备
        std::string protocol = deviceBaseInfo["attributes"]["protocol"];
        if (protocol != "protocol=rainbowA02" &&
            protocol != "protocol=rainbowC02glibc") {
          continue;
        }
        //根据设备编码确定REG,总是沿用已有的
        std::string device_id = deviceBaseInfo["device_id"];
        uint16_t reg = 0;
        std::string regStr;
        if (deviceMapper.find(device_id) != deviceMapper.end()) {
          regStr = deviceMapper[device_id];
          reg = std::stoi(regStr);
        } else {
          reg = (m_nextReg++);
          ++deviceIndex;
          deviceMapper[device_id] = std::to_string(reg);
          addDeviceFlag = true;
        }

        std::string deviceResource_id = deviceBaseInfo["resource_id"];
        //设备默认通信中断
        RegValue regValue("0");
        regValue.resourceID = deviceResource_id;
        if (m_ridReg.find(deviceResource_id) != m_ridReg.end()) {
          m_ridReg[deviceResource_id]->address = reg;
        } else {
          m_ridReg[deviceResource_id] = std::make_shared<RegFunCode>(reg);
        }
        regValue.funcCode = m_ridReg[deviceResource_id]->functionCode;
        m_regValueSnap[m_ridReg[deviceResource_id]->address] = regValue;

        ++regCount;

        //解析该设备的一组测点
        for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
          const nlohmann::json& spotInfo = spotsArray[si];

          std::string sid = spotInfo["id"];
          std::string spotResource_id = deviceResource_id + '_' + sid;
          if (m_ridReg.find(spotResource_id) != m_ridReg.end()) {
            m_ridReg[spotResource_id]->address = (++reg);
          } else {
            m_ridReg[spotResource_id] = std::make_shared<RegFunCode>((++reg));
          }

          std::string valueType = spotInfo["value_type"];
          std::string access = spotInfo["access"];
          bool isInteger = valueType[0] == 'i';
          RegValue spotRegValue(spotResource_id, access);
          spotRegValue.isInteger = isInteger;
          m_regValueSnap[m_ridReg[spotResource_id]->address] = spotRegValue;

          ++regCount;
          if (addDeviceFlag) {
            ++m_nextReg;
          }
        }
      }
      //该类型的资源解析结束,检查是否需要更新映射表
      if (addDeviceFlag) {
        mapper["reg_max"] = std::to_string(m_nextReg);
        mapper[deviceType] = deviceMapper;
        updateMapper = true;
      }
    }
    //保存新增资源
    if (updateMapper) {
      ModbusCenter::GetInstance().GetFileManager()->SaveDefaultMapper(mapper);
    }
  } catch (const std::exception& e) {
    Error(
        "beyond recovery error:{} happend when parse resource from cmdb !"
        "remove the mapping file:{} and try to restart modbus north",
        e.what(),
        ModbusCenter::GetInstance().GetFileManager()->GetDefaultMapperPath());
    return false;
  }
  Info("modbus update {} resource with default reg rule", regCount);
  return true;
}

//使用自定义规则解析设备、测点资源
bool RegManager::ParseResource(const nlohmann::json& resJson,
                               DelegateRID2REGMap& mapper) {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  int regCount = 0;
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
        if (mapper.find(ridDelegate) != mapper.end()) {
          auto& regFunCode = mapper[ridDelegate];
          //设备默认通信中断
          RegValue regValue("0");
          regValue.resourceID = deviceResource_id;
          if (m_ridReg.find(deviceResource_id) != m_ridReg.end()) {
            m_ridReg[deviceResource_id]->address =
                (uint16_t)std::stoi(regFunCode.first.c_str());
          } else {
            m_ridReg[deviceResource_id] = std::make_shared<RegFunCode>(
                (uint16_t)std::stoi(regFunCode.first.c_str()));
          }
          m_ridReg[deviceResource_id]->functionCode =
              (uint8_t)atoi(regFunCode.second.c_str());
          m_regValueSnap[m_ridReg[deviceResource_id]->address] = regValue;
          regCount++;
        }

        //解析该设备的一组测点
        for (std::size_t si = 0, sn = spotsArray.size(); si < sn; si++) {
          const nlohmann::json& spotInfo = spotsArray[si];

          std::string sid = spotInfo["id"];
          ridDelegate.second = sid;
          if (mapper.find(ridDelegate) == mapper.end()) continue;
          auto& regFunCode = mapper[ridDelegate];

          std::string spotResource_id = deviceResource_id + '_' + sid;
          if (m_ridReg.find(spotResource_id) != m_ridReg.end()) {
            m_ridReg[spotResource_id]->address =
                (uint16_t)std::stoi(regFunCode.first.c_str());
          } else {
            m_ridReg[spotResource_id] = std::make_shared<RegFunCode>(
                (uint16_t)std::stoi(regFunCode.first.c_str()));
          }
          m_ridReg[spotResource_id]->functionCode =
              (uint8_t)atoi(regFunCode.second.c_str());

          std::string valueType = spotInfo["value_type"];
          std::string access = spotInfo["access"];
          bool isInteger = valueType[0] == 'i';
          RegValue spotRegValue(spotResource_id, access);
          spotRegValue.isInteger = isInteger;
          m_regValueSnap[m_ridReg[spotResource_id]->address] = spotRegValue;
          regCount++;
        }
      }
    }
  } catch (const std::exception& e) {
    Error(
        "/r/n beyond recovery error:{} happend when parse resource from cmdb !"
        "mapping with diy table:{}, try to restart modbus north",
        e.what(),
        ModbusCenter::GetInstance().GetFileManager()->GetDIYFilePath());
    return false;
  }
  Info("modbus update {} resource with diy reg rule", regCount);
  return true;
}
/**
 * @brief 获取一批更新的资源的rid,只会在单个更新时调用
 *
 * @param resJson 资源json
 * @return std::vector 资源RID数组
 */
std::vector<std::string> RegManager::GetRIDFromResource(
    const nlohmann::json& resJson) {
  std::vector<std::string> res;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //以设备类型分组的一组设备、测点
      auto& resourceGroup = resJson[i];
      auto& deviceList = resourceGroup["devices"];
      auto& spotList = resourceGroup["spots"];

      for (int j = 0, count = deviceList.size(); j < count; j++) {
        //设备RID
        const nlohmann::json& deviceBaseInfo = deviceList[j];
        // 默认规则下，只获取板载IO设备
        std::string protocol = deviceBaseInfo["attributes"]["protocol"];
        if (protocol != "protocol=rainbowA02" &&
            protocol != "protocol=rainbowC02glibc") {
          continue;
        }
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
void RegManager::ResetResource() {
  std::lock_guard<std::shared_mutex> lock(m_mtxResource);
  m_ridReg.clear();
  m_regValueSnap.clear();
}

//通过flag区分此次更新是否需要带进度信息
bool RegManager::WithMsg(const std::string& flag) {
  return flag == MODBUS_EXPORT || flag == MODBUS_START;
}

uint16_t RegManager::GetRegOnDefaultRule() { return m_nextReg++; }

}  // namespace xboard
}  // namespace xbrother