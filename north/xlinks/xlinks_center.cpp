#include "xlinks_center.h"

#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <semaphore.h>
#include <unistd.h>
#include <errno.h>

#include "internal/pkg/proto/north/north.pb.h"
#include "north/util/north_util.h"
#include "north/util/shell_util.h"
#include "north/util/system.h"
#include "pkg/error/error_code.h"
#include "strings/x_split.h"
#include "xlinks_device_mapper.h"
#include "pkg/cmdbapi/resource_helper.h"
namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::Resource;
using internal::pkg::proto::north::ResourceBundle;

xlinksCenter::xlinksCenter()
    : m_pl(nullptr),
      m_xwebShm(nullptr),
      m_runSpotValue(false),
      m_runEvent(false),
      m_runResource(false) {
  m_clientMgr = std::make_shared<xlinksClientMgr>();
  logger = std::make_shared<DebugLogger>();
}

xlinksCenter::~xlinksCenter() { FreeNorth(); }

int xlinksCenter::InitNorth(INorthPlatform* pl) {
  Info("xlinksCenter::InitNorth begin - version:FIXED_20251025_2154");
  Info("Fixed issues: shared memory file_id=2, cleanup resources, retry mechanism");

  if (pl != nullptr) {
    m_pl = pl;
  } else {
    Error("INorthPlatform is null");
    return NORTH_CREATE_ERROR;
  }

  // 初始化共享内存
  if (!InitShm()) {
    Error("InitShm failed");
    return NORTH_CREATE_ERROR;
  }

  // 订阅测点值
  if (!InitSubSpotValue()) {
    Error("InitSubSpotValue failed");
    return NORTH_CREATE_ERROR;
  }

  // 订阅事件
  if (!InitSubEvent()) {
    Error("InitSubEvent failed");
    return NORTH_CREATE_ERROR;
  }

  // 启动线程
  StartThreads();

  Info("xlinksCenter::InitNorth success - version:FIXED_20251025_2154");
  return SUCCESS_X;
}

int xlinksCenter::FreeNorth() {
  Info("xlinksCenter::FreeNorth begin");

  // 停止线程
  StopThreads();

  // 清理所有客户端
  m_clientMgr->ClearClient();

  // 清理共享内存资源
  if (m_xwebShm != nullptr) {
    Debug("FreeNorth: cleaning up shared memory resources");
    CleanupExistingShmResources();
    m_xwebShm = nullptr;
  }

  Info("xlinksCenter::FreeNorth success");
  return SUCCESS_X;
}

bool xlinksCenter::InitShm() {
  // 清理可能存在的冲突资源
  CleanupExistingShmResources();
  
  m_xwebShm = GetShm("xweb-xnorth");
  // 修改 file_id 从 1 改为 2，避免资源冲突
  m_xwebShm->SetOption("/dev/shm/", 2, SHM_BUF_DEFAULT_SIZE);

  // 添加重试机制
  int retry_count = 0;
  const int max_retries = 3;
  
  while (retry_count < max_retries) {
    if (m_xwebShm->Open() >= 0) {
      m_xwebShm->SetListenPort(101);
      Info("InitShm success on attempt {}", retry_count + 1);
      return true;
    }
    
    retry_count++;
    Error("InitShm open xweb failed on attempt {}, error: {}", 
          retry_count, strerror(errno));
    
    if (retry_count < max_retries) {
      // 清理资源后重试
      CleanupExistingShmResources();
      sleep(1);  // 等待1秒后重试
    }
  }
  
  Error("InitShm failed after {} attempts", max_retries);
  return false;
}

void xlinksCenter::CleanupExistingShmResources() {
  Debug("CleanupExistingShmResources: cleaning up existing IPC resources");
  
  // 清理共享内存 (file_id = 1 和 2)
  for (int file_id = 1; file_id <= 2; file_id++) {
    key_t key = ftok("/dev/shm/", file_id);
    if (key != -1) {
      int shmid = shmget(key, 0, 0);
      if (shmid != -1) {
        Debug("Removing shared memory: key={}, shmid={}", key, shmid);
        shmctl(shmid, IPC_RMID, nullptr);
      }
    }
  }
  
  // 清理信号量
  for (int file_id = 1; file_id <= 2; file_id++) {
    std::string sem_name = "shm_" + std::to_string(file_id) + "_w";
    sem_t* sem = sem_open(sem_name.c_str(), 0);
    if (sem != SEM_FAILED) {
      Debug("Removing semaphore: {}", sem_name);
      sem_close(sem);
      sem_unlink(sem_name.c_str());
    }
  }
  
  Debug("CleanupExistingShmResources completed");
}

bool xlinksCenter::InitSubSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != 0) {
    Error("SubscribeValue failed: {}", getErrMsg(ret));
    return false;
  }

  Info("InitSubSpotValue success");
  return true;
}

bool xlinksCenter::InitSubEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != 0) {
    Error("SubscribeEvent failed: {}", getErrMsg(ret));
    return false;
  }

  Info("InitSubEvent success");
  return true;
}

int xlinksCenter::AddOption(const XnorthOption& option) {
  Debug("AddOption, id:{}", option.id());

  auto xlinkOpt = TransferOption(option);
  if (xlinkOpt == nullptr) {
    Error("TransferOption failed");
    return NORTH_REQUEST_ERROR;
  }

  auto client = m_clientMgr->GetClient(xlinkOpt);
  if (client == nullptr) {
    if (m_clientMgr->AddClient(xlinkOpt)) {
      Info("AddClient success, id:{}", xlinkOpt->sId);
      return SUCCESS_X;
    } else {
      Error("AddClient failed, id:{}", xlinkOpt->sId);
      return NORTH_ADD_ERROR;
    }
  } else {
    Error("Client already exists, id:{}", xlinkOpt->sId);
    return NORTH_ADD_ERROR;
  }
}

int xlinksCenter::UpdateOption(const XnorthOption& option) {
  Info("UpdateOption, id:{}", option.id());

  auto xlinkOpt = TransferOption(option);
  if (xlinkOpt == nullptr) return NORTH_REQUEST_ERROR;

  // 检查断点续传和TF卡
  if (option.breakpoint() == 1) {
    if (!NorthUtil::CheckTF()) {
      if (System::GetMachineType() == "RBC02-PRO") {
        std::string cmd = "df | grep /opt/data | awk '{print $4}'";
        std::string usage = "";
        writeSystemCmdWithResultNoEndl(cmd, usage);

        try {
          int usageLeft = std::stoi(usage);
          if (usageLeft < (10485760 / 2)) {
            Info("Available space less than 5GB, available:{}", usageLeft);
            return NORTH_SPACE_NOT_ENOUGH;
          }
        } catch (const std::exception& e) {
          Error("Parse disk usage failed: {}", e.what());
          return NORTH_REQUEST_ERROR;
        }
      } else {
        return NORTH_UPD_NO_TF_CARD_ERROR;
      }
    }
  }

  auto client = m_clientMgr->GetClient(xlinkOpt);
  if (client == nullptr) {
    // 客户端不存在，添加
    return AddOption(option);
  } else {
    // 检查是否需要重建连接
    auto oldOption = client->GetOption();
    if (oldOption->sIp != xlinkOpt->sIp || oldOption->port != xlinkOpt->port ||
        oldOption->sGuid != xlinkOpt->sGuid) {
      DeleteOption(option);
      return AddOption(option);
    }

    // 只更新配置
    client->SetOption(xlinkOpt);
    return SUCCESS_X;
  }
}

int xlinksCenter::DeleteOption(const XnorthOption& option) {
  Info("DeleteOption, id:{}", option.id());

  auto xlinkOpt = TransferOption(option);
  if (xlinkOpt == nullptr) return NORTH_REQUEST_ERROR;

  auto client = m_clientMgr->GetClient(xlinkOpt);
  if (client != nullptr) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_clientMgr->DeClient(xlinkOpt)) {
      Info("DeleteOption success, id:{}", xlinkOpt->sId);
      return SUCCESS_X;
    }
  } else {
    Error("Client not found, id:{}", xlinkOpt->sId);
  }

  return NORTH_DEL_ERROR;
}

int xlinksCenter::StartOption(const XnorthOption& option) {
  Info("StartOption, id:{}", option.id());
  // xlinks客户端在AddOption时自动启动
  return SUCCESS_X;
}

int xlinksCenter::StopOption(const XnorthOption& option) {
  Info("StopOption, id:{}", option.id());
  // 停止通过DeleteOption实现
  return SUCCESS_X;
}

int xlinksCenter::GetOptionStatus(const XnorthOption& option,
                                   std::string& status) {
  auto xlinkOpt = TransferOption(option);
  if (xlinkOpt == nullptr) return NORTH_REQUEST_ERROR;

  auto client = m_clientMgr->GetClient(xlinkOpt);
  if (client != nullptr) {
    status = client->GetConnectStatus();
    return SUCCESS_X;
  }

  status = "unknown";
  return NORTH_REQUEST_ERROR;
}

int xlinksCenter::RefreshOption(const XnorthOption& option) {
  Info("RefreshOption, id:{}", option.id());

  auto xlinkOpt = TransferOption(option);
  if (xlinkOpt == nullptr) return NORTH_REQUEST_ERROR;

  auto client = m_clientMgr->GetClient(xlinkOpt);
  if (client != nullptr) {
    // 通知推送资源
    NotifyXwebPushResource(client.get(), false);
    return SUCCESS_X;
  }

  return NORTH_REQUEST_ERROR;
}

int xlinksCenter::AdvanceRPCNorth(const XnorthOption& option,
                                   const std::string& url,
                                   const std::string& params,
                                   std::string& result) {
  Info("AdvanceRPCNorth, url:{}", url);
  // TODO: 实现高级RPC接口
  return SUCCESS_X;
}

int xlinksCenter::DebugConnectionNorth(std::string& params) {
  Info("DebugConnectionNorth");

  nlohmann::json j = nlohmann::json::array();

  for (auto& pair : m_clientMgr->GetAllClient()) {
    nlohmann::json item;
    item["id"] = pair.second->GetOption()->sId;
    item["status"] = pair.second->GetConnectStatus();
    j.push_back(item);
  }

  params = j.dump();
  return SUCCESS_X;
}

int xlinksCenter::Control(const std::string& spot_id,
                          const std::string& value) {
  Info("Control, spot_id:{}, value:{}", spot_id, value);
  
  // 调用平台接口执行下行控制
  if (m_pl == nullptr) {
    Error("Control failed: platform interface is null");
    return NORTH_REQUEST_ERROR;
  }
  
  int ret = m_pl->Control(spot_id, value);
  if (ret != SUCCESS_X) {
    Error("Control failed, spot_id:{}, value:{}, ret:{}, error:{}", 
          spot_id, value, ret, getErrMsg(ret));
  } else {
    Info("Control success, spot_id:{}, value:{}", spot_id, value);
  }
  
  return ret;
}

int xlinksCenter::AdvancedExecutor(const std::string& request,
                                    std::string& response) {
  Info("AdvancedExecutor, request:{}", request);
  
  // 调用平台接口执行高级RPC
  if (m_pl == nullptr) {
    Error("AdvancedExecutor failed: platform interface is null");
    return NORTH_REQUEST_ERROR;
  }
  
  int ret = m_pl->AdvanceRPCSouth(request, response);
  if (ret != SUCCESS_X) {
    Error("AdvancedExecutor failed, ret:{}, error:{}", ret, getErrMsg(ret));
  } else {
    Info("AdvancedExecutor success, response:{}", response);
  }
  
  return ret;
}

int xlinksCenter::EventConfirm(const std::string& eventID,
                                const std::string& type) {
  Info("EventConfirm, eventID:{}, type:{}", eventID, type);
  
  // 调用平台接口执行事件确认
  if (m_pl == nullptr) {
    Error("EventConfirm failed: platform interface is null");
    return NORTH_REQUEST_ERROR;
  }
  
  int ret = m_pl->EventConfir(eventID, type);
  if (ret != SUCCESS_X) {
    Error("EventConfirm failed, eventID:{}, type:{}, ret:{}, error:{}", 
          eventID, type, ret, getErrMsg(ret));
  } else {
    Info("EventConfirm success, eventID:{}, type:{}", eventID, type);
  }
  
  return ret;
}

void xlinksCenter::RecvSpotValue() {
  Info("RecvSpotValue thread started");

  bool hasValue = false;
#ifdef PUSHDIRECT
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  std::string data;
  PushValueReq req;
#endif
  
  while (m_runSpotValue) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
#else
    hasValue = m_valueQueue->Pop(data);
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      continue;
    }

    try {
#ifdef PUSHDIRECT
      // 直接使用wrapper中的数据
      if (wrapper && wrapper->spotvalues && !wrapper->spotvalues->empty()) {
        PushValue(wrapper->boardinfo, wrapper->spotvalues);
      }
#else
      if (!req.ParseFromString(data)) {
        Error("Parse PushValueReq failed");
        continue;
      }

      if (req.spots_size() == 0) continue;

      // 转换为SpotValue
      auto header = std::make_shared<SpotValue>();
      auto body = std::make_shared<std::vector<SpotValue>>();

      for (int i = 0; i < req.spots_size(); i++) {
        const auto& spot = req.spots(i);
        SpotValue sv;
        sv.resource_id = spot.resource_id();
        sv.value = spot.value();
        sv.status = (XbrotherStatus)spot.status();
        sv.time_ms = spot.time_ms();
        body->push_back(sv);
      }

      PushValue(header, body);
#endif

    } catch (const std::exception& e) {
      Error("RecvSpotValue exception: {}", e.what());
    }
  }

  Info("RecvSpotValue thread exited");
}

void xlinksCenter::RecvEvent() {
  Info("RecvEvent thread started");

  bool hasValue = false;
  std::shared_ptr<EventInfo> eventInfo;
  
  while (m_runEvent) {
    hasValue = m_eventQueue->PopEvent(eventInfo);
    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      continue;
    }

    try {
      // 推送事件到客户端
      PushEvent(eventInfo);

    } catch (const std::exception& e) {
      Error("RecvEvent exception: {}", e.what());
    }
  }

  Info("RecvEvent thread exited");
}

void xlinksCenter::RecvResource() {
  Info("RecvResource thread started");

  while (m_runResource) {
    // 简化实现：暂时不从共享内存读取资源
    // TODO: 实现从xweb共享内存读取资源变更
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }

  Info("RecvResource thread exited");
}

void xlinksCenter::PushValue(std::shared_ptr<SpotValue> header,
                              std::shared_ptr<std::vector<SpotValue>> body) {
  if (body == nullptr || body->empty()) return;

  // 网关模式：按 (deviceId, timestamp) 分组，同一设备同一时间的数据合并为一个包
  // resource_id 格式: {deviceId}_{propertyId}，例如: "0_1_6" -> deviceId="0_1", propertyId="6"
  // 使用 map<deviceId, map<timestamp, vector<SpotValue>>> 进行二级分组
  std::map<std::string, std::map<uint64_t, std::vector<SpotValue>>> deviceTimeGroups;
  
  for (const auto& spot : *body) {
    if (spot.resource_id.empty()) {
      Warn("SpotValue has empty resource_id, spot_id:{}, skipping", spot.id);
      continue;
    }
    
    // 解析 resource_id: {resourceId}_{propertyId}
    // 找到最后一个下划线，之前的是 resourceId，之后的是 propertyId
    size_t lastUnderscorePos = spot.resource_id.rfind('_');
    std::string resourceId;
    
    if (lastUnderscorePos != std::string::npos && lastUnderscorePos > 0) {
      // 有下划线，提取 resourceId（最后一个下划线之前的部分）
      resourceId = spot.resource_id.substr(0, lastUnderscorePos);
    } else {
      // 没有下划线，整个 resource_id 就是 resourceId
      resourceId = spot.resource_id;
    }
    
    if (resourceId.empty()) {
      Warn("Failed to extract resourceId from resource_id:{}, spot_id:{}, skipping", 
           spot.resource_id, spot.id);
      continue;
    }
    
    // 通过映射器获取真正的设备编码（device_id）
    std::string deviceId = XlinksDeviceMapper::GetInstance().GetDeviceId(resourceId);
    if (deviceId.empty()) {
      Warn("Failed to get deviceId for resourceId:{}, spot_id:{}, skipping", 
           resourceId, spot.id);
      continue;
    }
    
    // 使用 time_ms（毫秒时间戳）进行分组
    // 如果 time_ms 为 0，使用 timestamp * 1000
    uint64_t timestampMs = spot.time_ms > 0 ? spot.time_ms : (spot.timestamp * 1000);
    
    deviceTimeGroups[deviceId][timestampMs].push_back(spot);
  }

  int totalPackets = 0;
  for (const auto& devicePair : deviceTimeGroups) {
    totalPackets += devicePair.second.size();
  }
  
  Debug("PushValue: grouped {} devices, {} packets from {} spots", 
        deviceTimeGroups.size(), totalPackets, body->size());

  // 为每个 (deviceId, timestamp) 组合生成独立消息
  for (const auto& devicePair : deviceTimeGroups) {
    const std::string& childDeviceId = devicePair.first;  // 提取出的 deviceId
    const auto& timeGroups = devicePair.second;  // 该设备的时间分组
    
    for (const auto& timePair : timeGroups) {
      uint64_t timestampMs = timePair.first;  // 时间戳（毫秒）
      const auto& spots = timePair.second;    // 该时间点的所有测点
      
      // 构建 JetLinks 标准格式消息
      nlohmann::json j;
      j["deviceId"] = childDeviceId;  // 子设备ID
      j["timestamp"] = static_cast<int64_t>(timestampMs);  // 使用数据点的实际时间戳
      
      // 构建属性对象（按 JetLinks 标准格式）
      nlohmann::json properties;
      for (const auto& spot : spots) {
        // 从 resource_id 中提取 propertyId（最后一个下划线之后的部分）
        std::string propertyId;
        size_t lastUnderscorePos = spot.resource_id.rfind('_');
        
        if (lastUnderscorePos != std::string::npos && lastUnderscorePos < spot.resource_id.length() - 1) {
          // 提取最后一个下划线之后的部分作为 propertyId
          propertyId = spot.resource_id.substr(lastUnderscorePos + 1);
        } else {
          // 没有下划线或格式不对，使用 standard_id 或 spot.id
          propertyId = spot.standard_id.empty() 
                      ? std::to_string(spot.id) 
                      : spot.standard_id;
        }
        
        properties[propertyId] = spot.value;
      }
      j["properties"] = properties;

      std::string payload = j.dump();
      
      Debug("Pushing data for device:{}, timestamp:{}, properties count:{}", 
            childDeviceId, timestampMs, spots.size());

      // 分发给所有客户端（使用子设备专用 Topic）
      // Topic 格式: /{productId}/{gatewayId}/child/{childDeviceId}/properties/report
      for (auto& pair : m_clientMgr->GetAllClient()) {
        auto client = pair.second;
        if (client->IsConnect()) {
          client->PushValueForDevice(payload, childDeviceId);
        }
      }
    }
  }
}

void xlinksCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  if (eventInfo == nullptr) return;

  // 使用NorthUtil编码事件
  std::string data = NorthUtil::EncodeEventToPB(eventInfo);

  // 分发给所有客户端
  for (auto& pair : m_clientMgr->GetAllClient()) {
    auto client = pair.second;
    if (client->IsConnect()) {
      client->PushEvent(data);
    }
  }
}

void xlinksCenter::PushResource(const std::string& resource,
                                 const std::string& resource_transform,
                                 const std::string& id) {
  // 分发给指定客户端或所有客户端
  if (!id.empty()) {
    auto client = m_clientMgr->GetClient(id);
    if (client != nullptr && client->IsConnect()) {
      client->PushResource(resource);
    }
  } else {
    for (auto& pair : m_clientMgr->GetAllClient()) {
      auto client = pair.second;
      if (client->IsConnect()) {
        client->PushResource(resource);
      }
    }
  }
}

void xlinksCenter::NotifyXwebPushResource(xlinksClient* client,
                                           bool needclear) {
  if (client == nullptr) return;

  // 简化实现：使用HTTP通知（参考mqtt_center.cpp）
  // TODO: 实现HTTP请求通知xweb刷新资源
  Info("NotifyXwebPushResource, id:{}", client->GetOption()->sId);
}

void xlinksCenter::StartThreads() {
  Info("StartThreads");

  m_runSpotValue = true;
  m_runEvent = true;
  m_runResource = true;

  // 启动接收测点值线程（使用成员变量保存，避免资源泄漏）
  m_threadSpotValue = std::thread([this]() { RecvSpotValue(); });

  // 启动接收事件线程
  m_threadEvent = std::thread([this]() { RecvEvent(); });

  // 启动接收资源线程
  m_threadResource = std::thread([this]() { RecvResource(); });
  
  Info("All threads started successfully");
}

void xlinksCenter::StopThreads() {
  Info("StopThreads");

  // 设置停止标志
  m_runSpotValue = false;
  m_runEvent = false;
  m_runResource = false;

  // 等待所有线程安全退出
  if (m_threadSpotValue.joinable()) {
    m_threadSpotValue.join();
    Info("SpotValue thread stopped");
  }
  
  if (m_threadEvent.joinable()) {
    m_threadEvent.join();
    Info("Event thread stopped");
  }
  
  if (m_threadResource.joinable()) {
    m_threadResource.join();
    Info("Resource thread stopped");
  }
  
  Info("All threads stopped successfully");
}

std::shared_ptr<TNorthOption> xlinksCenter::TransferOption(
    const XnorthOption& option) {
  auto northOption = std::make_shared<TNorthOption>();

  northOption->sId = option.id();
  northOption->sName = option.name();

  // 从 option 字段解析 JSON 配置
  std::string productId = "jetlinks_gateway";  // 默认产品ID
  if (!option.option().empty()) {
    try {
      nlohmann::json optionJson = nlohmann::json::parse(option.option());
      
      // 解析产品ID
      if (optionJson.contains("productId") && optionJson["productId"].is_string()) {
        productId = optionJson["productId"].get<std::string>();
        Debug("Parsed productId from option: {}", productId);
      }
      
      // 解析认证配置
      if (optionJson.contains("authType") && optionJson["authType"].is_string()) {
        northOption->sAuthType = optionJson["authType"].get<std::string>();
        Debug("Parsed authType: {}", northOption->sAuthType);
      }
      
      // 解析 JetLinks 认证参数
      if (optionJson.contains("secureId") && optionJson["secureId"].is_string()) {
        northOption->sSecureId = optionJson["secureId"].get<std::string>();
        Debug("Parsed secureId: {}", northOption->sSecureId);
      }
      if (optionJson.contains("secureKey") && optionJson["secureKey"].is_string()) {
        northOption->sSecureKey = optionJson["secureKey"].get<std::string>();
        Debug("Parsed secureKey: [HIDDEN]");  // 不输出密钥
      }
      
      // 解析简单认证参数
      if (optionJson.contains("username") && optionJson["username"].is_string()) {
        northOption->sUsername = optionJson["username"].get<std::string>();
        Debug("Parsed username: {}", northOption->sUsername);
      }
      if (optionJson.contains("password") && optionJson["password"].is_string()) {
        northOption->sPassword = optionJson["password"].get<std::string>();
        Debug("Parsed password: [HIDDEN]");  // 不输出密码
      }
      
    } catch (const std::exception& e) {
      Error("Failed to parse option JSON: {}", e.what());
    }
  }
  northOption->sProductId = productId;

  // 从target解析IP和端口
  if (!option.target().empty()) {
    std::vector<std::string> parts;
    xbrother::util::SplitString(option.target(), ":", parts);
    if (parts.size() >= 2) {
      northOption->sIp = parts[0];
      northOption->port = std::stoi(parts[1]);
    }
  }

  // 设备GUID (deviceId)
  if (!option.guid().empty()) {
    
    northOption->sGuid = option.guid();
  }

  // 断点续传
  northOption->needBreakCache = option.breakpoint();

  // 缓存大小（使用默认值5MB）
  northOption->dMaxCache = 5.0;

  // 定时推送
  northOption->needTimingPush = option.timingpush();

  // 推送间隔
  if (option.pushinterval() > 0) {
    northOption->iPushInterval = option.pushinterval();
  }

  // 心跳间隔（使用默认值60秒）
  northOption->keepAlive = 60;

  Debug("TransferOption: {}", northOption->ToString());
  return northOption;
}

}  // namespace xboard
}  // namespace xbrother

