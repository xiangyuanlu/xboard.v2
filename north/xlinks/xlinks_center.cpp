#include "xlinks_center.h"

#include <fstream>
#include <nlohmann/json.hpp>

#include "internal/pkg/proto/north/north.pb.h"
#include "north/util/north_util.h"
#include "north/util/shell_util.h"
#include "north/util/system.h"
#include "pkg/error/error_code.h"
#include "strings/x_split.h"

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
  Info("xlinksCenter::InitNorth begin");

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

  Info("xlinksCenter::InitNorth success");
  return SUCCESS_X;
}

int xlinksCenter::FreeNorth() {
  Info("xlinksCenter::FreeNorth begin");

  // 停止线程
  StopThreads();

  // 清理所有客户端
  m_clientMgr->ClearClient();

  Info("xlinksCenter::FreeNorth success");
  return SUCCESS_X;
}

bool xlinksCenter::InitShm() {
  m_xwebShm = GetShm("xweb-xnorth");
  m_xwebShm->SetOption("/dev/shm/", 1, SHM_BUF_DEFAULT_SIZE);

  if (m_xwebShm->Open() < 0) {
    Error("InitShm open xweb failed");
    return false;
  }

  m_xwebShm->SetListenPort(101);
  Info("InitShm success");
  return true;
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
    if (m_clientMgr->DelClient(xlinkOpt)) {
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
  // TODO: 实现下行控制
  return SUCCESS_X;
}

int xlinksCenter::AdvancedExecutor(const std::string& request,
                                    std::string& response) {
  Info("AdvancedExecutor");
  // TODO: 实现高级执行器
  return SUCCESS_X;
}

int xlinksCenter::EventConfirm(const std::string& eventID,
                                const std::string& type) {
  Info("EventConfirm, eventID:{}, type:{}", eventID, type);
  // TODO: 实现事件确认
  return SUCCESS_X;
}

void xlinksCenter::RecvSpotValue() {
  Info("RecvSpotValue thread started");

  while (m_runSpotValue) {
    auto item = m_valueQueue->PopFront(100);
    if (item == nullptr) continue;

    try {
      PushValueReq req;
      if (!req.ParseFromArray(item->Data(), item->Size())) {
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
        sv.id = spot.id();
        sv.value = spot.value();
        sv.status = spot.status();
        sv.timestamp = spot.timestamp();
        body->push_back(sv);
      }

      PushValue(header, body);

    } catch (const std::exception& e) {
      Error("RecvSpotValue exception: {}", e.what());
    }
  }

  Info("RecvSpotValue thread exited");
}

void xlinksCenter::RecvEvent() {
  Info("RecvEvent thread started");

  while (m_runEvent) {
    auto item = m_eventQueue->PopFront(100);
    if (item == nullptr) continue;

    try {
      // TODO: 解析事件数据
      auto eventInfo = std::make_shared<EventInfo>();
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
    // 等待共享内存数据
    m_xwebShm->WaitData(101, 1000);

    std::string data;
    if (m_xwebShm->Read(data) > 0) {
      try {
        nlohmann::json j = nlohmann::json::parse(data);
        PushResource(j["resource"].dump(), j["transform"].dump());
      } catch (const std::exception& e) {
        Error("RecvResource parse failed: {}", e.what());
      }
    }
  }

  Info("RecvResource thread exited");
}

void xlinksCenter::PushValue(std::shared_ptr<SpotValue> header,
                              std::shared_ptr<std::vector<SpotValue>> body) {
  if (body == nullptr || body->empty()) return;

  // 转换为JSON格式
  nlohmann::json j;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;
  j["properties"] = nlohmann::json::array();

  for (const auto& spot : *body) {
    nlohmann::json item;
    item["id"] = spot.id;
    item["value"] = spot.value;
    item["status"] = spot.status;
    item["timestamp"] = spot.timestamp;
    j["properties"].push_back(item);
  }

  std::string payload = j.dump();

  // 分发给所有客户端
  for (auto& pair : m_clientMgr->GetAllClient()) {
    auto client = pair.second;
    if (client->IsConnect()) {
      // 预处理（定时推送过滤）
      if (client->Preprocess(header, body)) {
        client->PushValue(payload);
      }
    }
  }
}

void xlinksCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  if (eventInfo == nullptr) return;

  // 转换为JSON格式
  nlohmann::json j;
  j["eventId"] = eventInfo->event_id;
  j["timestamp"] = static_cast<int64_t>(std::time(nullptr)) * 1000LL;

  std::string payload = j.dump();

  // 分发给所有客户端
  for (auto& pair : m_clientMgr->GetAllClient()) {
    auto client = pair.second;
    if (client->IsConnect()) {
      client->PushEvent(payload);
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
  if (m_xwebShm == nullptr || client == nullptr) return;

  nlohmann::json j;
  j["action"] = "refresh";
  j["id"] = client->GetOption()->sId;
  j["needclear"] = needclear;

  std::string data = j.dump();
  m_xwebShm->Write(data);

  Info("NotifyXwebPushResource, id:{}", client->GetOption()->sId);
}

void xlinksCenter::StartThreads() {
  Info("StartThreads");

  m_runSpotValue = true;
  m_runEvent = true;
  m_runResource = true;

  // 启动接收测点值线程
  std::thread([this]() { RecvSpotValue(); }).detach();

  // 启动接收事件线程
  std::thread([this]() { RecvEvent(); }).detach();

  // 启动接收资源线程
  std::thread([this]() { RecvResource(); }).detach();
}

void xlinksCenter::StopThreads() {
  Info("StopThreads");

  m_runSpotValue = false;
  m_runEvent = false;
  m_runResource = false;

  // 等待线程结束
  std::this_thread::sleep_for(std::chrono::milliseconds(500));
}

std::shared_ptr<TNorthOption> xlinksCenter::TransferOption(
    const XnorthOption& option) {
  auto northOption = std::make_shared<TNorthOption>();

  northOption->sId = option.id();
  northOption->sName = option.name();

  // 从target解析IP和端口
  if (option.has_target()) {
    std::vector<std::string> parts = absl::StrSplit(option.target(), ':');
    if (parts.size() >= 2) {
      northOption->sIp = parts[0];
      northOption->port = std::stoi(parts[1]);
    }
  }

  // 设备GUID
  if (option.has_guid()) {
    northOption->sGuid = option.guid();
  }

  // 断点续传
  if (option.has_breakpoint()) {
    northOption->needBreakCache = option.breakpoint();
  }

  if (option.has_max_cache()) {
    northOption->dMaxCache = option.max_cache();
  }

  // 定时推送
  if (option.has_timing_push()) {
    northOption->needTimingPush = option.timing_push();
  }

  if (option.has_push_interval()) {
    northOption->iPushInterval = option.push_interval();
  }

  // 心跳间隔
  if (option.has_keep_alive()) {
    northOption->keepAlive = option.keep_alive();
  }

  Debug("TransferOption: {}", northOption->ToString());
  return northOption;
}

}  // namespace xboard
}  // namespace xbrother

