#include "internal/app/collect/collect_app.h"

#include <prometheus/gauge.h>
#include <prometheus/registry.h>
#include <prometheus/text_serializer.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <nlohmann/json.hpp>

#include "configs/config_json.h"
#include "internal/app/collect/south_datatransit_impl.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/ha/ha_util.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/role/role_manager.h"
#include "internal/pkg/sync/sync_client.h"
#include "internal/pkg/util/valuetrans.h"
#include "metrics.h"
#include "pkg/cmdbapi/resource_helper.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/os/dir.h"
#include "pkg/util/strings/x_split.h"

using internal::pkg::proto::collect::DriverDebug;
using internal::pkg::proto::collect::TestOpItem;
using internal::pkg::proto::common::CommonMsg;

namespace xbrother {
namespace xboard {

struct Packet_D {
  std::string packet;
  XPACK(O(packet));
};

struct Spot_D {
  std::string id;
  std::string name;
  std::string resource_id;
  std::string value;
  int64_t status;

  XPACK(O(id, name, resource_id, value, status));
};

struct Command_D {
  int64_t command_id;
  int64_t error_code;
  std::string error_msg;
  std::vector<Packet_D> interact;
  std::vector<Spot_D> spots;

  XPACK(O(command_id, error_code, error_msg, interact, spots));
};

struct DebugData {
  std::string debug_id;
  std::string resource_id;
  std::string version;
  std::vector<Command_D> commands;
  XPACK(O(debug_id, resource_id, version, commands));
};

//采集服务配置，对应collect.json
struct DebugResp {
  std::string error_code;
  std::string error_msg;
  DebugData data;
  XPACK(O(error_code, error_msg, data));
};

CollectApp* CollectApp::g_pCollectApp = new CollectApp;

CollectApp::CollectApp()
    : isStarted(false),
      isV3_(false),
      collect_main_thread_status_(false),
      processApp_(nullptr),
      debugMetricCount(0),
      appmgr_(nullptr),
      getBoardsUpdateTemplate_(false) {}

CollectApp::~CollectApp() {}

CollectApp* CollectApp::GetInstance() { return g_pCollectApp; }

int CollectApp::Init(IAppContext* context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //根据环境配置组合生成collect服务配置
  appmgr_ = dynamic_cast<AppManager*>(context);
  if (appmgr_ == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf* appConf = appmgr_->GetAppConfByName("collect");
  if (!appConf) {
    Error("GetAppConfByName collect return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<CollectConf>(appConf->conf,
                                                            collect_json, cfg_);

  //获取下游的处理器
  auto app = appmgr_->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  processApp_ = dynamic_cast<IBroker*>(app.get());
  if (processApp_ == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  // KE产品版本
  if (!cfg_->common.product.empty()) {
    isV3_ = cfg_->common.version == "v3";
  }

  //初始化CMDB客户端
  if (SUCCESS_X != (ret = resource::ResourceHelper::getHelper().Init(
                        cfg_->resource.mode, cfg_->resource.path,
                        cfg_->resource.ip, cfg_->resource.port,
                        cfg_->resource.retry_times, cfg_->resource.timeout,
                        cfg_->resource.per_count, cfg_->resource.list_uri,
                        cfg_->resource.info_uri, cfg_->resource.count_uri))) {
    Error("cmdb ResourceHelper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("cmdb ResourceHelper init success");

  //初始化Agent插件管理器
  pluginMgr_ = std::make_shared<AgentPluginManager>();

  //校验agents.json 避免xboard.v1的配置影响xboard.v2启动
  if (access(cfg_->agent_manager.agents.c_str(), F_OK) == 0) {
    try {
      nlohmann::json js;
      std::ifstream(cfg_->agent_manager.agents) >> js;
      auto jsConfig = js["agents"][0];
      if (!jsConfig.contains("protocols")) {
        std::ofstream fs(cfg_->agent_manager.agents);
        fs << agents_json;
        fs.close();
      }
    } catch (const std::exception& e) {
      Error("while checking agent.json Errors occur:{}", e.what());
    }
  }

  if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
                                       cfg_->agent_manager.agents,
                                       cfg_->agent_manager.protocol_path,
                                       cfg_->agent_manager.alp_protocol_path,
                                       cfg_->agent_manager.plugin_path))) {
    Error("agent plugin manager init failed:{}", getErrMsg(ret));

    return PLUGIN_INIT_ERROR;
  }

  Info("agent plugin manager init succes");

  //初始化取代配置
  initSubstituteConfig();
  initCapCmdConfig();

  //初始化失败队列
#ifdef LIBGO
  updateFailQueue_ = std::make_shared<co_chan<std::string>>(
      cfg_->agent_manager.failQueue.capacity);
#else
  updateFailQueue_ = std::make_shared<
      std::list<std::pair<std::string, DeviceChangeTaskType>>>();
#endif
  if (updateFailQueue_ == nullptr) {
    Error("updateFailQueue init failed");
    return QUEUE_INIT_ERROR;
  }

  // 调用processApp回调注册
  // ProcessApp * processApp=dynamic_cast<ProcessApp*>(processApp_);
  // if (processApp == nullptr) {
  //   Error("dynamic_cast process failed:{}", getErrMsg(APP_START_ERROR));
  //   return APP_START_ERROR;
  // }
  // processApp->RegisterCollectApp(this);

  // snapshotSpotValues_.max_load_factor(0.7);
  // snapshotSpotValues_.reserve(5000000);

  // 部署 ha_mode 注入：来自 collect_ke.json 的 ha 段（confd 渲染），
  // 再据此决定是否进入容灾热备模式并启动监控线程。
  const auto& haConf = appmgr_->GetHAConf();
  const auto& deployHa = cfg_->ha;
  xbrother::RoleManager::Instance().SetHaMode(deployHa.ha_mode);

  if (deployHa.IsDisasterRecoveryHotStandby()) {
    xbrother::RoleManager::Instance().StartMonitor();
    Info("RoleManager DR hot-standby started, ha_addr={}, self={}, mode={}, isMaster={}",
         haConf.ha_addr, haConf.self_ha_addr,
         xbrother::RoleManager::Instance().GetCurrentMode(),
         xbrother::RoleManager::Instance().IsMaster());

    if (!xbrother::kEnableHaDataSync) {
      Info("HA inter-xboard data sync is disabled");
    } else {
      // 备机 IP 来源：collect_ke.json -> ha.service_host（confd 从 /service/serviceHost 渲染），
      // 解析出的主机列表用本机网卡 IP 排除自身后剩余的一台即为备机。
      const auto hosts = deployHa.ServiceHostList();
      const auto localIps = xbrother::GetLocalIPv4Addresses();
      const std::string backupIp = xbrother::PickBackupIpFromHosts(hosts, localIps);
      if (backupIp.empty()) {
        Warn("HA backup_ip not resolved: service_host='{}', hosts_size={}, "
             "local_ips_size={}, SyncClient disabled",
             deployHa.service_host, hosts.size(), localIps.size());
      } else if (haConf.backup_port <= 0) {
        Warn("HA backup_port invalid ({}), SyncClient disabled", haConf.backup_port);
      } else {
        syncClient_ = std::make_shared<xbrother::SyncClient>();
        syncClient_->Init(backupIp, haConf.backup_port, haConf.sync_interval_ms);
        Info("HA backup resolved: backup={}:{} (from service_host='{}')",
             backupIp, haConf.backup_port, deployHa.service_host);

        xbrother::RoleManager::Instance().SetRoleChangeCallback(
            [this](bool isMaster) {
              if (isMaster) {
                if (syncClient_) syncClient_->Start();
                Info("Role changed to MASTER, SyncClient started");
              } else {
                if (syncClient_) syncClient_->Stop();
                Info("Role changed to STANDBY, SyncClient stopped");
              }
            });

        if (xbrother::RoleManager::Instance().IsMaster()) {
          syncClient_->Start();
          Info("SyncClient started (initial master), backup={}:{}", backupIp,
               haConf.backup_port);
        }
      }
    }
  } else {
    Info("HA mode '{}', running as master",
         deployHa.ha_mode.empty() ? "default" : deployHa.ha_mode);
  }

  Info("updateFailQueue init success");
  return SUCCESS_X;
}

int CollectApp::Start() {
  // auto eventApp = appmgr_->GetAppByName("event");
  // hasEventModule = eventApp != nullptr;
  if (!isStarted) {
    isReadyCollect_.store(false);
    //队列变更设备函数
    auto updateBoardFunc = [&] {
      bool flag = false;
      std::string resID;
      int ret = 0;
      getAllBoards_.store(false);
      Info("thread started succes for update board");
      bool firstLoad = true;
      while (collect_main_thread_status_) {
        if (!getAllBoards_.load() || getBoardsUpdateTemplate_.load()) {
          //从CMDB获取所有设备
          std::shared_ptr<resource::IBoardItems> bis;
          if (SUCCESS_X != (ret = resource::ResourceHelper::getHelper()
                                      .getResource()
                                      ->GetAllBoards(bis))) {
            Error("cmdb ResourceHelper GetAllBoards failed:{}", getErrMsg(ret));
#ifdef LIBGO
            co_sleep(5000);
#else
            std::this_thread::sleep_for(std::chrono::milliseconds(5000));
#endif
            continue;
          }
          getAllBoards_.store(true);
          if (getBoardsUpdateTemplate_.load() && !firstLoad) {
            getBoardsUpdateTemplate_.store(false);
          }

          //转成设备列表
          std::vector<std::shared_ptr<resource::IBoardItem>> boards;
          bis->GetBoardItems(boards);
          std::vector<std::shared_ptr<resource::IBoardItem>> boardsNotLoad;
          // 过滤掉已经添加的设备
          {
            std::lock_guard<std::mutex> lock(resToAgentLock_);
            for (auto& bd : boards) {
              if (resToAgent_.find(bd->GetResourceID()) == resToAgent_.end()) {
                boardsNotLoad.push_back(bd);
              }
            }
          }
          Info(
              "cmdb ResourceHelper GetAllBoards return {} boards, not load "
              "boards {}",
              boards.size(), boardsNotLoad.size());
          //启动采集代理，加载设备准备采集
          for (auto& board : boardsNotLoad) {
            if (firstLoad) {
              try
              {
                ret = initAddBoard(board);
                if (ret == SUCCESS_X) {
                  Info("addBoard board:{} success", board->GetResourceID());
                } else {
                  Error("addBoard board:{} failed", board->GetResourceID());
                  //              return ret;
                }
              }
              catch(const std::exception& e)
              {
                Error("initAddBoard board:{} failed:{}", board->GetResourceID(), e.what());
              } 
              catch(...)
              {
                Error("initAddBoard board:{} failed", board->GetResourceID());
              }
            } else {
              addTask(board->GetResourceID(), DEVICE_UPDATE);
              Info("resourceID {} ready to be add", board->GetResourceID());
            }
          }
          if (firstLoad) {
            try {
              ret = startCollectAfterInit();
              if (ret == SUCCESS_X) {
                Info("startCollectAfterInit success");
              } else {
                Error("startCollectAfterInit board failed");
                //              return ret;
              }
            } catch (const std::exception& e) {
              Error("startCollectAfterInit board failed:{}", e.what());
            } catch (...) {
              Error("startCollectAfterInit board failed");
            }
          }
          firstLoad = false;
        }

        isReadyCollect_.store(true);

        //从队列拿设备ID
#ifdef LIBGO
        flag = updateFailQueue_->TryPop(resID);

        //拿到设备ID则相应的采集代理更新设备，否则sleep
        if (flag && !resID.empty() && resID[0] != 'd') {
          ret = updateBoard(resID);
          if (ret == RESOURCE_GET_ERROR) {  //获取CMDB信息失败，继续重试
            flag = updateFailQueue_->TryPush(resID);
            if (!flag) {  //队列满，需检查CMDB服务
              Fatal("updateBoard TryPush resID:{} failed:queue is full", resID);
            }
          } else if (ret != SUCCESS_X) {  //其他错误，放弃重试
            Error("updateBoard resID:{} failed:give up retrying", resID);
          }
        } else {  //休眠若干毫秒
          co_sleep(cfg_->agent_manager.failQueue.sleepInterval);
        }
#else

        std::pair<std::string, DeviceChangeTaskType> task;
        int sec = cfg_->agent_manager.failQueue.sleepInterval;
        if (sec <= 0) sec = 1000;
        bool isEmpty = true;
        {
          std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);
          isEmpty = updateFailQueue_->empty();
        }
        if (isEmpty) {
          //无变更时休眠500ms，降低资源占用
          std::this_thread::sleep_for(std::chrono::milliseconds(500));
          continue;
        } else {
          {
            std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);
            task = updateFailQueue_->front();
            updateFailQueue_->pop_front();
          }
        }
        //有变更时按照配置的时间休眠，此时间影响增删设备的效率，最好小于50ms
        std::this_thread::sleep_for(std::chrono::milliseconds(sec));
        if (task.first.empty() || task.first[0] == 'd') {
          continue;
        }
        //拿到设备ID则相应的采集代理更新设备，否则sleep
        switch (task.second) {
          case DEVICE_UPDATE: {
            //添加board：如果没添加成功则重新返回队列
            ret = updateBoard(task.first);
            if (ret == RESOURCE_GET_ERROR) {  //获取CMDB信息失败，继续重试
              addUpdateFailToTask(task.first);
            } else if (ret != SUCCESS_X) {  //其他错误，放弃重试
              Error("updateBoard resID:{} failed:give up retrying", resID);
            }
          } break;
          case DEVICE_DEL:
            delBoardSpotValues(task.first);
            deleteBoard(task.first);
            break;
          default:
            break;
        }

#endif
      }
      Info("retry thread stopped success for update board");
    };

    collect_main_thread_status_ = true;
#ifdef LIBGO
    //启动失败队列重试协程
    go updateBoardFunc;

    //以独立的线程运行，并启动协程调度
    std::thread tm([&] {
      co_sched.Start(cfg_->agent_manager.coroutine.minThreadNumber,
                     cfg_->agent_manager.coroutine.maxThreadNumber);
    });
#else
    //启动失败队列重试线程
    std::thread tm(updateBoardFunc);
#endif
    Info("collect app started success");
    collect_main_thread_.swap(tm);
    isStarted = true;

    // 采集业务启动成功后，获取抓包配置参数，按照参数设置启动抓包
    int waitSec = 30;
    while ((!isReadyCollect_.load()) && (waitSec > 0)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      --waitSec;
    }

    if (isReadyCollect_.load()) {
      InvokeCapture();
    }
  }

  return SUCCESS_X;
}

int CollectApp::Stop() {
  int ret1 = 0;
  if (isStarted) {
    {  //释放掉采集代理
      int ret2 = 0;
#ifdef LIBGO
      std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
      std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
      for (auto& agent : nameToAgent_) {
        ret2 = agent.second->FreeDrv();
        if (ret2 != SUCCESS_X) {
          ret1 = ret2;
          Error("FreeDrv agentName:{} failed:{}", agent.first, getErrMsg(ret2));
        } else {
          Info("FreeDrv agentName:{} success", agent.first);
        }
      }
    }

#ifdef LIBGO
    //停止协程调度
    co_sched.Stop();
#endif
    //释放采集线程
    collect_main_thread_status_ = false;
    collect_main_thread_.join();

    // 停止HA主备同步
    if (syncClient_) {
      syncClient_->Stop();
      syncClient_.reset();
    }
    xbrother::RoleManager::Instance().StopMonitor();

    Info("collect app stopped success");
    isStarted = false;
  }

  return ret1;
}

std::string CollectApp::GetName() { return "collect"; }

std::string CollectApp::GetVersion() { return "0.0.1"; }

int CollectApp::GetTest(const ResourceID* request, TestResp* response) {
  //定位到Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::vector<int> res;
  int ret = agent->TestConnection(resID, res);
  if (ret != SUCCESS_X) {
    Error("{} agent TestConnection resID:{} failed:{}", findNameByAgent(agent),
          resID, getErrMsg(ret));
    return ret;
  }

  //国际化待考虑
  auto testErrMsg = [](int err_code) -> std::string {
    if (err_code == 0) return "正常";
    return "操作失败";
  };

  int size = res.size();
  if (size > 0) {
    TestOpItem* item = response->add_data();
    item->set_operate("打开端口");
    item->set_err_code(res[0]);
    item->set_err_msg(testErrMsg(res[0]));
  }
  if (size > 1) {
    TestOpItem* item = response->add_data();
    item->set_operate("收发命令");
    item->set_err_code(res[1]);
    item->set_err_msg(testErrMsg(res[1]));
  }
  return ret;
}

int CollectApp::GetValue(const ResourceID* request, GetValueResp* response) {
  //定位到Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::vector<std::string> ids{resID};
  std::vector<SpotValue> values;
  int ret = agent->GetValue(ids, values);
  //  int ret = getSpotValue(ids, values);
  if (ret != SUCCESS_X) {
    Error("{} agent GetValue resID:{} failed:{}", findNameByAgent(agent), resID,
          getErrMsg(ret));
    return ret;
  }

  //返回结果
  for (auto& spot : values) {
    internal::pkg::proto::common::SpotValue* sv = response->add_spots();
    //在这里修改一下测点状态，从event获取测点状态值
    XbrotherStatus status;
    if (GetSpotStatus(spot.resource_id, status) == SUCCESS_X)
      spot.status = status;
    // AU02 xweb 采集时间是 timestamp
    spot.timestamp = spot.collect_ms / 1000;
    SpotValue_Agent2Proto(spot, sv);
  }

  return ret;
}

int CollectApp::GetValueKE(const ResourceID* request,
                           GetValueKEResp* response) {
  const std::string& resID = request->resource_id();

  {
    std::lock_guard<std::mutex> guard_(devToSpotsLock_);
    if (devToSpots_.find(resID) != devToSpots_.end()) {
      auto spotList = devToSpots_[resID];
      {
        std::lock_guard<std::mutex> lock_(snapshotLock_);
        for (const auto& spotId : spotList) {
          if (snapshotSpotValues_.find(spotId) == snapshotSpotValues_.end()) {
            Error("There is no value  for  {}", spotId);
            continue;
          }
          auto spot = snapshotSpotValues_[spotId];
          internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
          SpotValue_Agent2Proto(*spot, sv);
        }
      }
    } else {
      Error("device:{} is not exist!,size:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
            resID, devToSpots_.size());
      return AGENT_BOARD_ERROR;
    }
  }

  //返回结果

  return SUCCESS_X;
}

int CollectApp::GetDebug(const ResourceDebugID* request, CommonMsg* response) {
  //定位到Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string logs;
  const std::string& debugID = request->debug_id();
  int ret = agent->AdvancedRPC(resID, "debug/info", "", logs);
  if (ret != SUCCESS_X) {
    Error("{} agent DebugConnection resID:{} debugID:{} failed:{}",
          findNameByAgent(agent), resID, debugID, getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_data(logs);
  return 0;
}

int CollectApp::GetSpot(const ResourceID* request, GetSpotResp* response) {
  return 0;
}
int CollectApp::GetCommunication(const ResourceIDs* request,
                                 GetBoardCommunicationResp* response) {
  //构造测点数组
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }
  //按Agent对测点分组
  std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>
      agentToResIDs;
  int ret = groupResourceIDsByAgent(ids, agentToResIDs);
  if (ret != SUCCESS_X) {
    Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
    return ret;
  }
  //调用Agent接口
  for (auto& a : agentToResIDs) {
    std::vector<OrderMetric> orderMetrics;
    BoardMetric boardMetric;
    ret = a.first->GetMetrics(ids[0], boardMetric, orderMetrics);
    if (ret != SUCCESS_X) {
      Error("{} agent GetMetrics failed:{}", findNameByAgent(a.first),
            getErrMsg(ret));
      return ret;
    }
    //返回结果
    response->set_sum_count(boardMetric.sum_count_);
    uint64_t normal_count =
        boardMetric.sum_count_ - boardMetric.no_response_count_ -
        boardMetric.check_error_count_ - boardMetric.not_enough_count_ -
        boardMetric.bits_error_count_ - boardMetric.other_error_count_;
    response->set_normal_count(normal_count);
    response->set_no_response_count(boardMetric.no_response_count_);
    response->set_check_error_count(boardMetric.check_error_count_);
    response->set_not_enough_count(boardMetric.not_enough_count_);
    response->set_bits_error_count(boardMetric.bits_error_count_);
    response->set_other_error_count(boardMetric.other_error_count_);
    response->set_average_collect_interval(boardMetric.average_collect_interval_);
    response->set_max_collect_interval(boardMetric.max_collect_interval_);
    response->set_min_collect_interval(boardMetric.min_collect_interval_);
    response->set_error_code(SUCCESS_X);
    std::sort(orderMetrics.begin(), orderMetrics.end(),
              [](const OrderMetric& a, const OrderMetric& b) -> bool {
                return a.id_ < b.id_;
              });
    int32_t cmdIdx = 0;
    for (auto& order : orderMetrics) {
      internal::pkg::proto::collect::OrdersCount* orders =
          response->add_orders_count();
      orders->set_id(order.id_);
      orders->set_decs("读命令" + std::to_string(cmdIdx));
      orders->set_sum_count(order.sum_count_);
      normal_count = order.sum_count_ - order.no_response_count_ -
                     order.check_error_count_ - order.not_enough_count_ -
                     order.bits_error_count_ - order.other_error_count_;
      orders->set_normal_count(normal_count);
      orders->set_no_response_count(order.no_response_count_);
      orders->set_check_error_count(order.check_error_count_);
      orders->set_not_enough_count(order.not_enough_count_);
      orders->set_bits_error_count(order.bits_error_count_);
      orders->set_other_error_count(order.other_error_count_);
      auto time =
          std::chrono::system_clock::from_time_t(order.last_collect_time_);
      auto time_t = std::chrono::system_clock::to_time_t(time);
      std::tm tm = *std::localtime(&time_t);
      std::ostringstream oss;
      oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
      orders->set_last_collect_time(oss.str());
      internal::pkg::proto::collect::OrdersInterval* interval =
          response->add_orders_interval();
      interval->set_id(order.id_);
      interval->set_decs("读命令" + std::to_string(cmdIdx));
      interval->set_max_send_interval(order.max_send_interval_);
      interval->set_average_send_interval(order.average_send_interval_);
      interval->set_min_send_interval(order.min_send_interval_);
      cmdIdx++;
    }
  }
  return SUCCESS_X;
}
int CollectApp::GetStatus(const ResourceIDs* request, GetStatusResp* response) {
  //构造测点数组
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }

  //按Agent对测点分组
  std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>
      agentToResIDs;
  int ret = groupResourceIDsByAgent(ids, agentToResIDs);
  if (ret != SUCCESS_X) {
    Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
    return ret;
  }

  //调用Agent接口
  for (auto& a : agentToResIDs) {
    std::vector<SpotValue> values;
    ret = a.first->GetValue(a.second, values);
    if (ret != SUCCESS_X) {
      Error("{} agent GetValue failed:{}", findNameByAgent(a.first),
            getErrMsg(ret));
      return ret;
    }

    //返回结果
    for (auto& board : values) {
      internal::pkg::proto::collect::BoardInfo* info = response->add_data();
      info->set_resource_id(board.resource_id);
      info->set_name("");
      info->set_is_collect(board.status != StopCollect);
      info->set_status(board.status);
      info->set_reason(board.reserve1);
      info->set_error_code(0);
    }
  }
  if (response->data().empty()) {
    Error("GetStatus response data empty, no board status => AGENT_BOARD_ERROR(201) device not load or load failed");
    return AGENT_BOARD_ERROR;
  }

  return ret;
}

int CollectApp::DelDevice(const ResourceIDs* request, Empty* response) {
  //构造测点数组
  int size = request->resource_id_size();
  for (int i = 0; i < size; ++i) {
    addTask(request->resource_id(i), DEVICE_DEL);
  }
  return SUCCESS_X;
}

int CollectApp::GetTask(const ResourceID* request, CommonMsg* response) {
  //定位Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }
  //调用Agent接口
  std::string res;
  int ret = agent->AdvancedRPC(resID, "capture/status", "", res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} capture/status failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  if (res.empty()) {
    Error("{} agent AdvancedRPC resID:{} capture/status return null",
          findNameByAgent(agent), resID);
    return UNKNOW_ERROR;
  }
  //返回结果
  response->set_data(res);
  return ret;
}

int CollectApp::GetTaskCommand(const ResourceID* request, CommonMsg* response) {
  //定位Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res;
  int ret = agent->AdvancedRPC(resID, "board/commands", "", res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} board/commands failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  if (res.empty()) {
    Error("{} agent AdvancedRPC resID:{} board/commands return null",
          findNameByAgent(agent), resID);
    return UNKNOW_ERROR;
  }

  //返回结果
  response->set_data(res);
  return ret;
}

int CollectApp::PostValue(const PostValueReq* request,
                          PostValueToWebResp* response) {
  //需要的测点
  std::vector<std::string> ids;
  std::unordered_map<std::string, bool> needSpots;
  int size = request->spots_size();
  for (int i = 0; i < size; ++i) {
    needSpots[request->spots(i)] = true;
    ids.emplace_back(request->spots(i));
  }

  //定位到Agent
  const std::string& boardID = request->resource_id();
  auto agent = findAgentByResourceID(boardID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, boardID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          boardID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::vector<SpotValue> values;
  int ret = agent->GetValue(ids, values);
  if (ret != SUCCESS_X) {
    Error("{} agent GetValue boardID:{} failed:{}", findNameByAgent(agent),
          boardID, getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_resource_id(boardID);
  for (auto& spot : values) {
    //只提取需要的测点值
    if (needSpots.find(spot.resource_id) != needSpots.end()) {
      internal::pkg::proto::common::SpotValueToWeb* sv = response->add_spots();
      XbrotherStatus status;
      if (GetSpotStatus(spot.resource_id, status) == SUCCESS_X)
        spot.status = status;
      if (isSubstituted(spot)) {
        std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
        auto kv = spotToSubstitute_.find(spot.resource_id);
        SpotValueWeb_Agent2Proto(spot, sv, kv->second->substitute_time_ / 1000,
                                 kv->second->substitute_value_);
      } else {
        SpotValueWeb_Agent2Proto(spot, sv);
      }
    }
  }

  return ret;
}

int CollectApp::PostValueKE(const PostValueReq* request,
                            PostValueKEResp* response) {
  //需要的测点
  std::vector<std::string> needSpots;
  int size = request->spots_size();
  for (int i = 0; i < size; ++i) {
    needSpots.push_back(request->spots(i));
  }

  const std::string& resID = request->resource_id();

  //返回结果
  response->set_resource_id(resID);

  {
    std::lock_guard<std::mutex> guard_(devToSpotsLock_);
    if (devToSpots_.find(resID) == devToSpots_.end()) {
      Error("devToSpots_ missing resID:{} (size={}) => AGENT_BOARD_ERROR(201) device not load or load failed",
            resID, devToSpots_.size());
      return AGENT_BOARD_ERROR;
    }
  }

  {
    std::lock_guard<std::mutex> lock_(snapshotLock_);
    for (auto& spotID : needSpots) {
      //只提取需要的测点值
      if (snapshotSpotValues_.find(spotID) == snapshotSpotValues_.end()) {
        Error("There is no value  for  {}", spotID);
        continue;
      }

      auto spot = snapshotSpotValues_[spotID];

      internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
      SpotValue_Agent2Proto(*spot, sv);
    }
  }

  return SUCCESS_X;
}

int CollectApp::PostStatus(const PostStatusReq* request, Empty* response) {
  //构造测点数组
  Error("PostStatus Enter8");
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }

  //按Agent对测点分组
  std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>
      agentToResIDs;
  int ret = groupResourceIDsByAgent(ids, agentToResIDs);
  if (ret != SUCCESS_X) {
    Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
    return ret;
  }
  Error("PostStatus Enter9");
  if (agentToResIDs.empty()) {
    Error("agentToResIDs empty, maybe device:{} did not load or device do not exist => AGENT_BOARD_ERROR(201)",
          ids.empty() ? std::string("<none>") : ids[0]);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  const bool& is_collect = request->is_collect() != 0;
  for (auto& pair : agentToResIDs) {
    int retry = 3;
    do {
      if (is_collect) {  //只修改采集状态
        ret = pair.first->StartBoardCollect(pair.second);
      } else {  //只修改采集状态
        ret = pair.first->StopBoardCollect(pair.second);
      }

      if (ret != SUCCESS_X) {
        Error("{} agent Start/Stop BoardCollect failed:{}",
              findNameByAgent(pair.first), getErrMsg(ret));
      } else {
        Info("{} agent Start/Stop BoardCollect success",
             findNameByAgent(pair.first));
      }
      // 如果设备没有添加，或者被错误删除，重新刷新下设备缓存.这里只对一个设备的做容错
      if (ret == AGENT_BOARD_ERROR && pair.second.size() == 1) {
        auto res = updateBoard(pair.second.at(0));
        if (res) {
          Error("updateBoard board:{} failed:{}", pair.second.at(0),
                getErrMsg(res));
        }
      }
      if (pair.second.size() != 1) {
        retry = 0;
      }
      --retry;
    } while (ret == AGENT_BOARD_ERROR && retry > 0);
    Error("PostStatus Enter10");
    if (ret != SUCCESS_X) {
      Error("{} agent Start/Stop BoardCollect failed:{}",
            findNameByAgent(pair.first), getErrMsg(ret));
      return ret;
    }
  }

  return ret;
}

int CollectApp::PostControl(const PostControlReq* request, Empty* response) {
  return Control(request->resource_id(), request->value());
}

int CollectApp::Control(const std::string& spot_id, const std::string& value) {
  //由传入测点ID得到设备ID
  std::string boardID;
  std::vector<std::string> v;
  util::SplitString(spot_id, "_", v);
  if (v.size() > 1) {
    boardID = v[0] + "_" + v[1];
  } else {
    Error("spot_id:{} format err", spot_id);
    return PARAMS_ERROR;
  }

  //定位Agent
  auto agent = findAgentByResourceID(boardID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, boardID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          boardID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = agent->Control(boardID, spot_id, value);
  if (ret != SUCCESS_X) {
    Error("{} agent Control spot_id:{} failed:{} ret:{}", findNameByAgent(agent),
          spot_id, getErrMsg(ret), ret);
  }
  return ret;
}

int CollectApp::PostDevice(const ResourceIDs* request, Empty* response) {
  int ret = 0;
  std::string resID;
  int size = request->resource_id_size();
  if (size <= 0) {
    Error("post device resource size is error");
    return PARAMS_ERROR;
  }
  Info("PostDevice Enter 8");
  for (int i = 0; i < size; ++i) {
    resID = request->resource_id(i);

#ifdef LIBGO
    bool flag = false;
    ret = updateBoard(resID);
    if (ret == RESOURCE_GET_ERROR) {  //获取CMDB信息失败，重试
      flag = updateFailQueue_->TryPush(resID);
      if (!flag) {  //队列满，需检查CMDB服务
        Fatal("updateBoard TryPush resID:{} failed:queue is full", resID);
        return ret;
      } else {
        ret = SUCCESS_X;
      }
    } else if (ret != SUCCESS_X) {  //其他错误，放弃重试
      Fatal("updateBoard resID:{} failed:give up retrying", resID);
      ret = SUCCESS_X;
    }
#else
    addTask(resID, DEVICE_UPDATE);
    Info("PostDevice Enter 9");
    ret = SUCCESS_X;
#endif
  }

  return ret;
}

int CollectApp::SynPostDevice(const BoardList* request, CommonMsg2* response) {
  //同步添加设备接口
  int ret = 0;
  int size = request->board_list_size();
  for (int i = 0; i < size; ++i) {
    auto bi = std::make_shared<resource::BoardItem4KE>();
    auto brd = request->board_list(i);
    bi->resource_id = brd.resource_id();
    bi->name = brd.name();
    bi->protocol = brd.protocol();
    bi->limit_interval = brd.limit_interval();
    bi->is_collect = brd.is_collect();
    bi->transfer = brd.transfer();
    bi->status_rule = brd.status_rule();
    bi->board_type = brd.device_type();
    bi->is_virtual = brd.is_virtual();
    ret = synUpdateBoard(bi);

    if (ret != SUCCESS_X) {
      response->set_error_code(std::to_string(ret));
      return ret;
    }
  }

  response->set_error_code(std::to_string(ret));
  response->set_error_msg("success");

  return SUCCESS_X;
}

int CollectApp::PostTask(const TaskInfo* request, Empty* response) {
  //定位Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //构造参数
  std::string params, res;
  SetCapParamFromHttp(params, request);

  // 持久化保存配置
  SaveCapCmdConfig(request);

  //调用Agent接口
  int ret = 0;
  if (request->status() == CAPTURE_STATUS_START) {
    ret = agent->AdvancedRPC(resID, "capture/start", params, res);
  } else if (request->status() == CAPTURE_STATUS_STOP) {
    ret = agent->AdvancedRPC(resID, "capture/stop", params, res);
  } else {
    Error("status:{} failed:wrong params", request->status());
    return PARAMS_ERROR;
  }

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} status:{} params:{} failed:{}",
          findNameByAgent(agent), resID, request->status(), params,
          getErrMsg(ret));
  }
  return ret;
}

int CollectApp::PostDriverSetting(const PostDriverSettingReq* request,
                                  CommonMsg* response) {
  //驱动调试设备信息
  std::shared_ptr<resource::BoardItem> board =
      std::make_shared<resource::BoardItem>();
  board->resource_id = "d_" + std::to_string(++debugMetricCount);
  board->is_collect = 0;
  board->limit_interval = request->limit_interval();
  board->board_type = request->board_type();
  board->transfer = request->transfer();
  board->protocol = request->protocol();
  board->status_rule = "status_rule=1;param=3";

  //添加到采集代理
  int ret = addBoard(board);
  if (ret != SUCCESS_X) return ret;

  //定位Agent
  auto agent = findAgentByResourceID(board->resource_id);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, board->resource_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          board->resource_id);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res;
  ret = agent->AdvancedRPC(board->resource_id, "board/commands",
                           board->resource_id, res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} board/commands failed:{}",
          findNameByAgent(agent), board->resource_id, getErrMsg(ret));
    return ret;
  }

  response->set_data(res);
  return 0;
}

int CollectApp::PostDriverDebug(const PostDriverDebugReq* request,
                                CommonMsg* response) {
  //定位Agent
  const std::string& resID = request->debug_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  if (request->status() == 1) {
    ret = agent->AdvancedRPC(resID, "debug/start", request->commands(), res);
  } else {
    ret = agent->AdvancedRPC(resID, "debug/stop", "", res);
  }

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} debug/start params:{} failed:{}",
          findNameByAgent(agent), resID, request->commands(), getErrMsg(ret));
    return ret;
  }
  response->set_data(res);
  return ret;
}

int CollectApp::GetDriverDebug(const ResourceDebugID* request,
                               CommonMsg* response) {
  //定位Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string logs;
  int ret = agent->AdvancedRPC(resID, "debug/info", "", logs);
  if (ret != SUCCESS_X) {
    Error("{} agent Debug resID:{} failed:{}", findNameByAgent(agent), resID,
          getErrMsg(ret));
    return ret;
  }

  //获取设备采集状态
  std::vector<std::string> resource_list{resID};
  std::vector<SpotValue> values;
  ret = agent->GetValue(resource_list, values);
  if (ret != SUCCESS_X) {
    Error("{} agent GetValue resID:{} failed:{}", findNameByAgent(agent), resID,
          getErrMsg(ret));
    return ret;
  }

  response->set_data(logs);
  return ret;
}

int CollectApp::VirtualOperate(const VirtualReq* request, CommonMsg* response) {
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res = "";

  int ret = agent->AdvancedRPC(resID, request->operate(), request->data(), res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
          findNameByAgent(agent), resID, request->operate(), request->data(),
          getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_data(res);
  return ret;
}

int CollectApp::PostUpdateTemplate(const TemplateIDs* request,
                                   Empty* response) {
#ifdef LIBGO
  std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
  std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
  for (auto& iter : agentToName_) {
    int size = request->device_type_size();
    for (int i = 0; i < size; ++i) {
      std::string dType = request->device_type(i);
      iter.first->UpdateTemplate(dType);
    }
  }
  /************************ 更新设备缓存 ************************/
  getBoardsUpdateTemplate_.store(true);
  Info("Upadte Template Success.");
  return SUCCESS_X;
}

int CollectApp::PostUpdateProtocols(const UpdateProtocolsReq* request,
                                    Empty* response) {
  std::string AgentName = "";
  for (const auto& protocol : request->protocols()) {
    auto res = pluginMgr_->GetAgentName(protocol, AgentName);
    if (res) {
      Error("GetAgentName protocol:{} failed:{}", protocol, getErrMsg(res));
      break;
    }
    if (nameToAgent_.find(AgentName) == nameToAgent_.end()) {
      Error("could find the agent by protocol:{}", protocol);
      continue;
    }
    auto agent = nameToAgent_[AgentName];
    if (agent == nullptr) {
      Error("Agent:{} is null", AgentName);
      break;
    }
    std::vector<std::string> brds;
    {
      // incase of dead lock
      std::lock_guard<std::mutex> lock(resToAgentLock_);
      for (auto& k : resToAgent_) {
        if (k.second = agent) brds.push_back(k.first);
      }
    }

    for (const auto& brd : brds) {
      res = updateBoard(brd);
      if (res) {
        Error("updateBoard board:{} failed:{}", brd, getErrMsg(res));
      }
    }
  }
  Info("Upadte Protocols Success.");
  return SUCCESS_X;
}

int CollectApp::GetConfigUI(const GetConfigUiReq* request,
                            GetConfigUiResp* response) {
  return 0;
}

//普罗米修斯监控指标输出
int CollectApp::GetMetrics(const Empty* request, std::string& response) {
  //使用同一个registry不能有同名的metric，即使不同类型也会导致exception
  std::vector<OrderMetric> orderMetrics;
  BoardMetric boardMetric;
  int ret;
  HierarchicalDeviceMonitor monitor;
  int32_t i = 0;

  for (auto& pair : resToAgent_) {
    Info("GetMetrics res {}", pair.first);
    ret = pair.second->GetMetrics(pair.first, boardMetric, orderMetrics);
    if (ret == SUCCESS_X) {
      i = 0;
      std::sort(orderMetrics.begin(), orderMetrics.end(),
                [](const OrderMetric& a, const OrderMetric& b) -> bool {
                  return a.id_ < b.id_;
                });
      for (auto& order_metric : orderMetrics) {
        monitor.registerDeviceOrder(pair.first,
                                    "读命令" + std::to_string(i));
        int32_t normal_order =
            order_metric.sum_count_ - order_metric.check_error_count_ -
            order_metric.not_enough_count_ - order_metric.bits_error_count_ -
            order_metric.other_error_count_;
        monitor.updateDeviceOrderMetric(pair.first,
                                        "读命令" + std::to_string(i),
                                        "发包总数", order_metric.sum_count_);
        monitor.updateDeviceOrderMetric(pair.first,
                                        "读命令" + std::to_string(i),
                                        "正常回包数", normal_order);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "异常回包数:校验错误数", order_metric.check_error_count_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "异常回包数:长度不够（收包超时）", order_metric.not_enough_count_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "异常回包数:特征位不符", order_metric.bits_error_count_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "其他异常包（解析函数失败）", order_metric.other_error_count_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "最后一次采集时间", order_metric.last_collect_time_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "平均收发包时间", order_metric.average_send_interval_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "最大收发包时间", order_metric.max_send_interval_);
        monitor.updateDeviceOrderMetric(
            pair.first, "读命令" + std::to_string(i),
            "最小收发包时间", order_metric.min_send_interval_);
        i++;
      }

      int32_t normal = boardMetric.sum_count_ - boardMetric.check_error_count_ -
                       boardMetric.not_enough_count_ -
                       boardMetric.bits_error_count_ -
                       boardMetric.other_error_count_;
      monitor.updateDeviceMetric(pair.first, "发包总数",
                                 boardMetric.sum_count_);
      monitor.updateDeviceMetric(pair.first, "正常回包数", normal);
      monitor.updateDeviceMetric(pair.first, "异常回包数:校验错误数",
                                 boardMetric.check_error_count_);
      monitor.updateDeviceMetric(pair.first, "异常回包数:长度不够（收包超时）",
                                 boardMetric.not_enough_count_);
      monitor.updateDeviceMetric(pair.first, "异常回包数:特征位不符",
                                 boardMetric.bits_error_count_);
      monitor.updateDeviceMetric(pair.first, "其他异常包（解析函数失败）",
                                 boardMetric.other_error_count_);
      monitor.updateDeviceMetric(pair.first, "平均采集周期(ms)", boardMetric.average_collect_interval_);
      monitor.updateDeviceMetric(pair.first, "最大采集周期(ms)", boardMetric.max_collect_interval_);
      monitor.updateDeviceMetric(pair.first, "最小采集周期(ms)", boardMetric.min_collect_interval_);
    }
  }
  std::ostringstream ss;
  prometheus::TextSerializer tsl;
  tsl.Serialize(ss, monitor.getRegistry()->Collect());
  Info("TextSerializer text {}", ss.str());
  response = ss.str();
  return SUCCESS_X;
}

//取代
int CollectApp::PostEnableSubtitute(
    const BatchEnableSubstitutesRequest* request, CommonMsg* response) {
  int ret = SUCCESS_X;
  std::string result = "not found";
  bool needPersist = false;

  auto req_num = 0;
  if ((req_num = request->resource_ids_size()) > CN_MAX_SUB_NUM) {
    Error("request enable substitute num: {} out of limit {} ", req_num,
          CN_MAX_SUB_NUM);
    return PARAMS_ERROR;
  }

  std::string sub_source = request->substitute();
  for (const auto& id : request->resource_ids()) {
    std::string resource_id = id;

    std::vector<std::string> id_vec;
    xbrother::util::SplitString(resource_id, "_", id_vec);
    if (id_vec.size() < 2) {
      Error("id:{} format error", id);
      continue;
    }

    std::string board_id = id_vec[0] + "_" + id_vec[1];
    auto agent = findAgentByResourceID(board_id);
    if (agent == nullptr) {
      Error("can not find agent from board_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
            board_id);
      return AGENT_BOARD_ERROR;
    }

    std::string spot_id = resource_id;
    if (id_vec.size() >= 5) {
      //兼容标准化id构成的测点id   stand_id => resource_id
      auto it = standIdToResourceId_.find(resource_id);
      if (it == standIdToResourceId_.end()) {
        Error("can not find spot_id from resource_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
              resource_id);
        return AGENT_BOARD_ERROR;
      }
      spot_id = it->second;
    }

    ret = agent->AdvancedRPC(board_id, "substitute/enable", spot_id, result);
    if (result == "not found") {
      Debug(" collect platform proccess substitued enable request for {}",
            resource_id);

      std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
      if (spotToSubstitute_.find(spot_id) != spotToSubstitute_.end()) {
        Debug("substitute spot:{} exists, be ignored", resource_id);
        continue;
      }

      auto sub_cfg = make_shared<SubstituteConfig>();
      sub_cfg->board_id_ = board_id;  //设备ID
      sub_cfg->spot_id_ = spot_id;    //测点ID
      sub_cfg->substitute_source_ = sub_source;
      spotToSubstitute_[spot_id] = sub_cfg;
      needPersist = true;
    } else {
      Info(" collect agent proccess substitued enable request for {}", id);
    }
  }

  //落盘
  if (needPersist && cfg_->substitute.persist) {
    nlohmann::json js;
    nlohmann::json jsSubstitute = nlohmann::json::array();
    std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
    for (const auto& s : spotToSubstitute_) {
      nlohmann::json jsTemp;
      jsTemp["board_id"] = s.second->board_id_;
      jsTemp["spot_id"] = s.second->spot_id_;
      jsTemp["substitute_switch_"] = s.second->substitute_switch_;
      jsTemp["substitute_quality"] = s.second->substitute_quality_;
      jsTemp["substitute_time"] = s.second->substitute_time_;
      jsTemp["substitute_value"] = s.second->substitute_value_;
      jsTemp["substitute_source"] = s.second->substitute_source_;
      jsSubstitute.push_back(jsTemp);
    }
    js["substitutes"] = jsSubstitute;
    try {
      std::ofstream(cfg_->substitute.path) << std::setw(4) << js;
    } catch (const std::exception& e) {
      Error("write substitutes failed , err:{}", e.what());
      ret = FILE_WRITE_ERROR;
    }
  }

  return ret;
}

int CollectApp::PostUpdateSubtitute(
    const BatchUpdateSubstitutesRequest* request, CommonMsg* response) {
  int ret = SUCCESS_X;
  std::string result = "not found";
  bool needPersist = false;

  auto req_num = 0;
  if ((req_num = request->substitutes_size()) > CN_MAX_SUB_NUM) {
    Error("request update substitute num: {} out of limit {} ", req_num,
          CN_MAX_SUB_NUM);
    return PARAMS_ERROR;
  }

  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now)
                    .time_since_epoch()
                    .count();
  std::string sub_source = request->substitute();
  for (const auto& sub : request->substitutes()) {
    std::vector<std::string> id_vec;

    std::string resource_id = sub.resource_id();
    xbrother::util::SplitString(resource_id, "_", id_vec);
    if (id_vec.size() < 2) {
      Error("id:{} format error", resource_id);
      continue;
    }

    std::string board_id = id_vec[0] + "_" + id_vec[1];
    auto agent = findAgentByResourceID(board_id);
    if (agent == nullptr) {
      Error("can not find agent from board_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
            board_id);
      return AGENT_BOARD_ERROR;
    }

    std::string spot_id = resource_id;
    if (id_vec.size() >= 5) {
      //兼容标准化id构成的测点id   stand_id => resource_id
      auto it = standIdToResourceId_.find(resource_id);
      if (it == standIdToResourceId_.end()) {
        Error("can not find spot_id from resource_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
              resource_id);
        return AGENT_BOARD_ERROR;
      }
      spot_id = it->second;
    }

    ret = agent->AdvancedRPC(board_id, "substitute/update", spot_id, result);
    if (result == "not found") {
      Debug(" collect platform proccess substitued update request for {}",
            resource_id);

      auto ori_cfg = spotToSubstitute_[spot_id];
      ori_cfg->board_id_ = board_id;
      ori_cfg->spot_id_ = spot_id;
      ori_cfg->substitute_switch_ = true;
      ori_cfg->substitute_value_ =
          sub.is_str() ? sub.str() : std::to_string(sub.val());
      ori_cfg->substitute_quality_ = sub.quality();
      ori_cfg->substitute_time_ = now_ms;
      ori_cfg->substitute_source_ = sub_source;
      if (!sub_source.empty() &&
          ori_cfg->substitute_source_.find(sub_source) == std::string::npos) {
        ori_cfg->substitute_source_ = sub_source + ";";
      }
      needPersist = true;
    } else {
      Info(" collect agent proccess substitued enable request for {}",
           resource_id);
    }
  }

  //落盘
  if (needPersist && cfg_->substitute.persist) {
    nlohmann::json js;
    nlohmann::json jsSubstitute = nlohmann::json::array();
    std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
    for (const auto& s : spotToSubstitute_) {
      nlohmann::json jsTemp;
      jsTemp["board_id"] = s.second->board_id_;
      jsTemp["spot_id"] = s.second->spot_id_;
      jsTemp["substitute_switch_"] = s.second->substitute_switch_;
      jsTemp["substitute_quality"] = s.second->substitute_quality_;
      jsTemp["substitute_time"] = s.second->substitute_time_;
      jsTemp["substitute_value"] = s.second->substitute_value_;
      jsSubstitute.push_back(jsTemp);
    }
    js["substitutes"] = jsSubstitute;
    try {
      std::ofstream(cfg_->substitute.path) << std::setw(4) << js;
    } catch (const std::exception& e) {
      Error("write substitutes failed , err:{}", e.what());
      ret = FILE_WRITE_ERROR;
    }
  }

  return ret;
}

int CollectApp::PostDisableSubtitute(
    const BatchDisableSubstitutesRequest* request, CommonMsg* response) {
  int ret = SUCCESS_X;
  std::string result = "not found";
  bool needPersist = false;

  auto req_num = 0;
  if ((req_num = request->resource_ids_size()) > CN_MAX_SUB_NUM) {
    Error("request disable substitute num: {} out of limit {} ", req_num,
          CN_MAX_SUB_NUM);
    return PARAMS_ERROR;
  }

  std::string sub_source = request->substitute();
  for (const auto& id : request->resource_ids()) {
    std::vector<std::string> id_vec;

    std::string resource_id = id;
    xbrother::util::SplitString(resource_id, "_", id_vec);
    if (id_vec.size() < 2) {
      Error("id:{} format error", resource_id);
      continue;
    }

    std::string board_id = id_vec[0] + "_" + id_vec[1];
    auto agent = findAgentByResourceID(board_id);
    if (agent == nullptr) {
      Error("can not find agent from board_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
            board_id);
      return AGENT_BOARD_ERROR;
    }

    std::string spot_id = resource_id;
    if (id_vec.size() >= 5) {
      //兼容标准化id构成的测点id   stand_id => resource_id
      auto it = standIdToResourceId_.find(resource_id);
      if (it == standIdToResourceId_.end()) {
        Error("can not find spot_id from resource_id:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
              resource_id);
        return AGENT_BOARD_ERROR;
      }
      spot_id = it->second;
    }

    ret = agent->AdvancedRPC(board_id, "substitute/disable", spot_id, result);
    if (result == "not found") {
      Debug(" collect platform proccess substitued update request for {}",
            resource_id);

      std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
      if (spotToSubstitute_.find(spot_id) == spotToSubstitute_.end()) {
        Error("substitute spot:{} dosen't exist", resource_id);
        return PARAMS_ERROR;
      }

      auto ori_cfg = spotToSubstitute_[spot_id];
      auto pos = std::string::npos;
      if (!sub_source.empty() && !((pos = ori_cfg->substitute_source_.find(
                                        sub_source)) == std::string::npos)) {
        ori_cfg->substitute_source_.erase(pos, sub_source.length() + 1);
      } else {
        spotToSubstitute_.erase(spot_id);
      }

      needPersist = true;
    } else {
      Info(" collect agent proccess substitued enable request for {}", id);
    }
  }

  //落盘
  if (needPersist && cfg_->substitute.persist) {
    nlohmann::json js;
    nlohmann::json jsSubstitute = nlohmann::json::array();
    std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
    for (const auto& s : spotToSubstitute_) {
      nlohmann::json jsTemp;
      jsTemp["board_id"] = s.second->board_id_;
      jsTemp["spot_id"] = s.second->spot_id_;
      jsTemp["substitute_quality"] = s.second->substitute_quality_;
      jsTemp["substitute_time"] = s.second->substitute_time_;
      jsTemp["substitute_value"] = s.second->substitute_value_;
      jsSubstitute.push_back(jsTemp);
    }
    js["substitutes"] = jsSubstitute;
    try {
      std::ofstream(cfg_->substitute.path) << std::setw(4) << js;
    } catch (const std::exception& e) {
      Error("write substitutes failed , err:{}", e.what());
      ret = FILE_WRITE_ERROR;
    }
  }

  return ret;
}

//========================================================================================================================//

int CollectApp::PushValue(const PushValueReq* request, Empty* response) {
  int ret = 0;

#ifndef PUSHDIRECT
  //将请求序列化成字符串，由下游处理器的订阅者理解data格式
  std::string data;
  if (!request->SerializeToString(&data)) {
    Error("SerializeToString failed");
    return PROTOBUF_SERIAL_ERROR;
  }

  //将数据发送给下游的处理器，传入队列名和数据
  // std::string strPreVaule = "preValue";
  ret = processApp_->Publish(cfg_->publish.valueTopic, data);
  if (ret != SUCCESS_X) {
    Error("Publish to topic:{} failed:{}", cfg_->publish.valueTopic,
          getErrMsg(ret));
  }
#endif

  return ret;
}

std::string millisecondsToDateTime(uint64_t milliseconds) {
    // 转换为秒和毫秒
    time_t seconds = milliseconds / 1000;
    int millis = milliseconds % 1000;
    // 转换为本地时间
    std::tm* localTime = std::localtime(&seconds);
    // 格式化输出
    std::ostringstream oss;
    oss << std::put_time(localTime, "%Y-%m-%d %H:%M:%S");
    oss << "." << std::setfill('0') << std::setw(3) << millis;
    return oss.str();
}

int CollectApp::PushValue(const SpotValue& bv, const std::vector<SpotValue>& svs) {
  int ret = 0;

  if (bv.status == XbrotherStatus::UnKown) {
    // Error("PublishValue failed:{} status is 255", bv.resource_id);
    return ret;
  }

  // Get previous status before checkSpotValueIsSend updates the snapshot
  XbrotherStatus prevStatus = XbrotherStatus::UnKown;
  {
    auto it = snapshotSpotValues_.find(bv.resource_id);
    if (it != snapshotSpotValues_.end()) {
      prevStatus = it->second->status;
    }
  }
  bool boardIsSend = checkSpotValueIsSend(bv, true);
  // if (prevStatus != XbrotherStatus::UnKown && bv.status != prevStatus) {
  //   Info("board status changed: {} status {} boardIsSend:{}", bv.resource_id, bv.status, boardIsSend);
  // }
  //循环svs对比，过滤无变化的测点值
  std::vector<SpotValue> svsNew;
  for (auto& sv : svs) {
    {
      auto itSpot = devToSpots_[bv.resource_id].find(sv.resource_id);
      if (itSpot == devToSpots_[bv.resource_id].end()) {
        std::lock_guard<std::mutex> guard_(devToSpotsLock_);
        devToSpots_[bv.resource_id].emplace(sv.resource_id);
      }
    }
    // spotIds.emplace(sv.resource_id);
    if (checkSpotValueIsSend(sv) || boardIsSend) {
      auto sv_cp = sv;
      //取代功能
      // if (isSubstituted(sv)) {
      auto ret = substitute(sv_cp);
      if (ret) {
        Trace("substitute spot:{} val from {} to {} , qual from {} to {}",
              sv.resource_id, sv_cp.value, sv.value, sv_cp.quality, sv.quality);
      }
      // Trace("push board {} status {}, spot {} status {} value {}", bv.resource_id, bv.status, sv.resource_id, sv.status, sv.value);
      svsNew.push_back(sv_cp);
      //SpotShot("spot {}, value {}, collect time {}", sv.resource_id, sv.value, millisecondsToDateTime(sv.collect_ms));
    }
  }

  //设备也是一个测点，当设备和测点信息无变化时，就不推送了
  if (!boardIsSend && svsNew.size() == 0) {
    return ret;
  }

#ifdef PUSHDIRECT
  //开启数据直推，无需序列化，直接调用下游的接口
  std::string strTopic = cfg_->publish.valueTopic;
  // if (hasEventModule) strTopic = "preValue";
  ret = processApp_->Publish(/*cfg_->publish.valueTopic*/ strTopic, bv, svsNew);
  if (ret != SUCCESS_X) {
    Error("PublishValue failed:{}", getErrMsg(ret));
  }
#else
  //构造请求参数
  PushValueReq request;
  SpotValue_Agent2Proto(bv, request.mutable_board());
  for (auto& value : svsNew) {
    SpotValue_Agent2Proto(value, request.add_spots());
  }

  //调用接口
  Empty response;
  ret = PushValue(&request, &response);
  if (ret != SUCCESS_X) {
    Error("PushValue failed:{}", getErrMsg(ret));
  }
#endif

  // HA主备同步：主机将变化测点推送到备机
  if (xbrother::kEnableHaDataSync &&
      xbrother::RoleManager::Instance().IsMaster() && syncClient_ &&
      !svsNew.empty()) {
    syncClient_->PushChangedSpots(svsNew);
  }

  return ret;
}

int CollectApp::PullValue(const ResourceIDs* request, PullValueResp* response) {
  //构造参数
  int size = request->resource_id_size();
  std::vector<std::string> ids(size);
  for (int i = 0; i < size; ++i) {
    ids[i] = request->resource_id(i);
  }

  //调用接口
  std::vector<SpotValue> svs;
  int ret = PullValue(ids, svs);
  if (ret != SUCCESS_X) {
    Error("PullValue failed:{}", getErrMsg(ret));
    return ret;
  }

  //构造返回结果
  for (auto& value : svs) {
    SpotValue_Agent2Proto(value, response->add_spots());
  }

  return SUCCESS_X;
}

int CollectApp::PullValue(const std::vector<std::string>& ids,
                          std::vector<SpotValue>& svs) {
  //按Agent对测点分组
  std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>
      agentToResIDs;
  int ret = groupResourceIDsByAgent(ids, agentToResIDs);
  if (ret != SUCCESS_X) {
    Error("groupResourceIDsByAgent failed:{}", getErrMsg(ret));
    return ret;
  }

  //调用Agent接口
  svs.reserve(ids.size());
  for (auto& pair : agentToResIDs) {
    // svs预申请内存空间，供各个Agent共享，减少内存
    // Agent实现GetValue时只可往svs中push_back数据
    ret = pair.first->GetValue(pair.second, svs);
    if (ret != SUCCESS_X) {
      Error("{} agent GetValue failed:{}", findNameByAgent(pair.first),
            getErrMsg(ret));
      return ret;
    }
  }

  return SUCCESS_X;
}

IBlobPusher* CollectApp::BlobPusherCreate() {
  //获取下游的北向业务
  if (appmgr_ == nullptr) return nullptr;
  auto app = appmgr_->GetAppByName("north");
  if (app == nullptr) {
    Error("GetAppByName north failed:{}", getErrMsg(APP_START_ERROR));
    return nullptr;
  }
  INorthPlatform* northPlatform = dynamic_cast<INorthPlatform*>(app.get());
  if (northPlatform == nullptr) {
    Error("dynamic_cast INorthPlatform failed:{}", getErrMsg(APP_START_ERROR));
    return nullptr;
  }
  Info("CollectApp BlobPusherCreate");
  return northPlatform->BlobPusherCreate();
}

int CollectApp::BlobPusherDestory(IBlobPusher* blobPusher) {
  //获取下游的北向业务
  if (appmgr_ == nullptr) return -1;
  auto app = appmgr_->GetAppByName("north");
  if (app == nullptr) {
    Error("GetAppByName north failed:{}", getErrMsg(APP_START_ERROR));
    return -1;
  }
  INorthPlatform* northPlatform = dynamic_cast<INorthPlatform*>(app.get());
  if (northPlatform == nullptr) {
    Error("dynamic_cast INorthPlatform failed:{}", getErrMsg(APP_START_ERROR));
    return -1;
  }
  Info("CollectApp BlobPusherDestory");

  return northPlatform->BlobPusherDestory(blobPusher);
}

int CollectApp::GetCollectConfig(
    std::unordered_map<std::string, std::string>& config) {
  config.emplace("template_path", cfg_->agent_manager.template_path);
  config.emplace("protocol_path", cfg_->agent_manager.protocol_path);
  config.emplace("alp_protocol_path", cfg_->agent_manager.alp_protocol_path);
  config.emplace("plugin_path", cfg_->agent_manager.plugin_path);
  config.emplace("virtual_path", cfg_->agent_manager.virtual_path);
  config.emplace("lua_extra_library", cfg_->agent_manager.lua_extra_library);
  config.emplace("analog",
                 std::to_string(cfg_->agent_manager.default_priority.analog));
  config.emplace("digital",
                 std::to_string(cfg_->agent_manager.default_priority.digital));
  config.emplace("control",
                 std::to_string(cfg_->agent_manager.default_priority.control));
  config.emplace("alarm",
                 std::to_string(cfg_->agent_manager.default_priority.alarm));
  config.emplace("config",
                 std::to_string(cfg_->agent_manager.default_priority.config));
  config.emplace("break_off_value", cfg_->agent_manager.break_off_value);
  config.emplace("collect_rule", cfg_->agent_manager.collect_rule);
  config.emplace("repeat_push_interval",
                 cfg_->agent_manager.repeat_push_interval);
  config.emplace("collect_thread_watchdog_check_interval_ms",
                  cfg_->agent_manager.collect_thread_watchdog_check_interval_ms);
  config.emplace("collect_thread_watchdog_stall_ms",
                  cfg_->agent_manager.collect_thread_watchdog_stall_ms);
  config.emplace("collect_thread_watchdog_restart_cooldown_ms",
                  cfg_->agent_manager.collect_thread_watchdog_restart_cooldown_ms);
  config.emplace("collect_thread_watchdog_max_interrupt_attempts",
                    cfg_->agent_manager.collect_thread_watchdog_max_interrupt_attempts);
   
 
  return 0;
}

int CollectApp::AdvanceRPCSouth(const std::string& requestJsonStr,
                                std::string& response) {
  // Info("{} called", __FUNCTION__);
  nlohmann::json requestJson;
  try {
    requestJson = nlohmann::json::parse(requestJsonStr);
  } catch (const std::exception& e) {
    Error("{} called with params {} failed, error: {}", __FUNCTION__,
          requestJsonStr, e.what());
    return PARAMS_ERROR;
  };
  std::string param = requestJson["param"];
  std::string url = requestJson["url"];
  std::string requestData = requestJson["requestBody"];
  auto agent = findAgentByResourceID(param);
  if (agent == nullptr) {
    //不是boardID则扔给采集平台处理
    if (param == "collect") {
      if (url == "BatchEnableSubstitutes") {
        BatchEnableSubstitutesRequest request;
        auto sts = JsonStringToMessage(
            StringPiece(requestData.data(), requestData.size()), &request);
        if (!sts.ok()) {
          Error("{} Json format error :{}", __FUNCTION__, requestData);
          return PARAMS_ERROR;
        }
        CommonMsg response;
        return PostEnableSubtitute(&request, &response);
      } else if (url == "BatchDisableSubstitutes") {
        BatchDisableSubstitutesRequest request;
        auto sts = JsonStringToMessage(
            StringPiece(requestData.data(), requestData.size()), &request);
        if (!sts.ok()) {
          Error("{} Json format error :{}", __FUNCTION__, requestData);
          return PARAMS_ERROR;
        }
        CommonMsg response;
        return PostDisableSubtitute(&request, &response);
      } else if (url == "BatchUpdateSubstitutes") {
        BatchUpdateSubstitutesRequest request;
        auto sts = JsonStringToMessage(
            StringPiece(requestData.data(), requestData.size()), &request);
        if (!sts.ok()) {
          Error("{} Json format error :{}", __FUNCTION__, requestData);
          return PARAMS_ERROR;
        }
        CommonMsg response;
        return PostUpdateSubtitute(&request, &response);
      }
    }
  } else {
    //调用Agent接口
    return agent->AdvancedRPC(param, url, requestJsonStr, response);
  }
  return FUNCTION_NOT_EXIST_ERROR;
}

int CollectApp::AdvanceRPCNorth(const std::string& requestJsonStr,
                                std::string& response) {
  return FUNCTION_NOT_EXIST_ERROR;
}

int CollectApp::ListSettingGroups(const ListSettingGroupsRequest* request,
                                  ListSettingGroupsResponse* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);

  ret = agent->AdvancedRPC(resID, "ListSettingGroups", requestStr, res);

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} ListSettingGroups failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);
  return ret;
}

int CollectApp::GetSettingGroupPreset(
    const GetSettingGroupPresetRequest* request, SettingGroupPreset* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "GetSettingGroupPreset", requestStr, res);

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} GetSettingGroupPreset failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);
  return ret;
}

int CollectApp::GetEnableSettingGroupPreset(
    const GetEnableSettingGroupPresetRequest* request,
    GetEnableSettingGroupPresetResponse* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }
  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret =
      agent->AdvancedRPC(resID, "GetEnableSettingGroupPreset", requestStr, res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} GetEnableSettingGroupPreset failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);
  return ret;
}

int CollectApp::BeginUpdateSettingGroupPreset(
    const BeginUpdateSettingGroupPresetRequest* request,
    BeginUpdateSettingGroupPresetResponse* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "BeginUpdateSettingGroupPreset", requestStr,
                           res);

  if (ret != SUCCESS_X) {
    Error(
        "{} agent AdvancedRPC resID:{} BeginUpdateSettingGroupPreset failed:{}",
        findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);
  return ret;
}

int CollectApp::CommitUpdateSettingGroupPreset(
    const CommitUpdateSettingGroupPresetRequest* request, Empty* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }
  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "CommitUpdateSettingGroupPreset", requestStr,
                           res);

  if (ret != SUCCESS_X) {
    Error(
        "{} agent AdvancedRPC resID:{} CommitUpdateSettingGroupPreset "
        "failed:{}",
        findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  return ret;
}

int CollectApp::EnableSettingGroupPreset(
    const EnableSettingGroupPresetRequest* request, Empty* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "EnableSettingGroupPreset", requestStr, res);

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} EnableSettingGroupPreset failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }

  return ret;
}

int CollectApp::ListSetPoints(const ListSetpointsRequest* request,
                              ListSetpointsResponse* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "ListSetPoints", requestStr, res);

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} ListSetPoints failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
    return ret;
  }
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);
  return ret;
}

int CollectApp::BatchUpdateSetPoints(const BatchUpdateSetpointsRequest* request,
                                     BatchUpdateSetpointsResponse* response) {
  //定位Agent
  const std::string& resID = request->name();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Error("findAgentByResourceID failed, resID:{} => AGENT_BOARD_ERROR(201) device not load or load failed",
          resID);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = 0;
  std::string res;
  std::string requestStr;
  google::protobuf::util::JsonOptions options;
  options.preserve_proto_field_names = true;
  google::protobuf::util::MessageToJsonString(*request, &requestStr, options);
  ret = agent->AdvancedRPC(resID, "BatchUpdateSetPoints", requestStr, res);
  google::protobuf::StringPiece sp(res);
  google::protobuf::util::JsonStringToMessage(sp, response);

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} BatchUpdateSetPoints failed:{}",
          findNameByAgent(agent), resID, getErrMsg(ret));
  }
  return ret;
}

int CollectApp::addBoard(const std::shared_ptr<resource::IBoardItem>& board) {
  //构建设备信息BoardInfo
  BoardInfo boardInfo;
  AgentConf* conf;
  Info("ResourceID:{}", board->GetResourceID());
  Info("BoardType:{}", board->GetBoardType());
  Info("IsCollect:{}", board->GetIsCollect());
  Info("LimitInterval:{}", board->GetLimitInterval());
  Info("Name:{}", board->GetName());
  Info("Protocol:{}", board->GetProtocol());
  Info("StatusRule:{}", board->GetStatusRule());
  Info("Transfer:{}", board->GetTransfer());
  Info("IsVirtual:{}", board->GetVirtual());

  int ret = constructBoardInfo(board, boardInfo, conf);
  if (ret != SUCCESS_X) {
    Error("constructBoardInfo failed");
    return ret;
  }

  //如果采集代理未创建，则创建采集代理并初始化，否则返回创建过的采集代理
  bool newFlag = false;
  std::shared_ptr<Agent> agent = createAgent(conf->name, newFlag);
  if (agent == nullptr) {
    Error("createAgent agentName:{} return null", conf->name);
    return AGENT_CREATE_ERROR;
  }
  if (newFlag) {  //新创建采集代理初始化
    ret = initAgent(agent, conf);
    if (ret != SUCCESS_X) {
      Error("initAgent path:{} agentName:{} failed:{}", conf->path, conf->name,
            getErrMsg(ret));
      return ret;
    }
    Info("initAgent path:{} agentName:{} success", conf->path, conf->name);
  }

  //管理采集代理
  nameToAgentLock_.lock();
  nameToAgent_[conf->name] = agent;
  agentToName_[agent] = conf->name;
  nameToAgentLock_.unlock();

  //采集代理添加设备并自动启动采集
  ret = agent->AddBoard(boardInfo);

  if (ret != SUCCESS_X) {
    Error("AddBoard agentName:{} board:{} failed:{}", conf->name,
          boardInfo.resource_id, getErrMsg(ret));
    return ret;
  }
  Info("AddBoard agentName:{} board:{} success", conf->name,
       boardInfo.resource_id);

  //构建测点与采集代理映射关系
#ifdef LIBGO
  std::lock_guard<co_mutex> lock(resToAgentLock_);
#else
  std::lock_guard<std::mutex> lock(resToAgentLock_);
#endif
  auto it = resToAgent_.find(boardInfo.resource_id);
  if (it == resToAgent_.end()) {
    resToAgent_[boardInfo.resource_id] = agent;
  } else if (it->second != agent) {  //不允许同一设备加载到多个采集代理
    Error("AddBoard board:{} to agentName:{} but added to agentName:{} before",
          boardInfo.resource_id, conf->name, findNameByAgent(it->second));
    return AGENT_CROSS_COLLECT_ERROR;
  }

  return SUCCESS_X;
}

int CollectApp::initAddBoard(
    const std::shared_ptr<resource::IBoardItem>& board) {
  //构建设备信息BoardInfo
  BoardInfo boardInfo;
  AgentConf* conf;
  Info("ResourceID:{}", board->GetResourceID());
  Info("BoardType:{}", board->GetBoardType());
  Info("IsCollect:{}", board->GetIsCollect());
  Info("LimitInterval:{}", board->GetLimitInterval());
  Info("Name:{}", board->GetName());
  Info("Protocol:{}", board->GetProtocol());
  Info("StatusRule:{}", board->GetStatusRule());
  Info("Transfer:{}", board->GetTransfer());
  Info("IsVirtual:{}", board->GetVirtual());

  int ret = constructBoardInfo(board, boardInfo, conf);
  if (ret != SUCCESS_X) {
    Error("constructBoardInfo failed");
    return ret;
  }

  //如果采集代理未创建，则创建采集代理并初始化，否则返回创建过的采集代理
  bool newFlag = false;
  std::shared_ptr<Agent> agent = createAgent(conf->name, newFlag);
  if (agent == nullptr) {
    Error("createAgent agentName:{} return null", conf->name);
    return AGENT_CREATE_ERROR;
  }
  if (newFlag) {  //新创建采集代理初始化
    ret = initAgent(agent, conf);
    if (ret != SUCCESS_X) {
      Error("initAgent path:{} agentName:{} failed:{}", conf->path, conf->name,
            getErrMsg(ret));
      return ret;
    }
    Info("initAgent path:{} agentName:{} success", conf->path, conf->name);
  }
  //管理采集代理
  nameToAgentLock_.lock();
  nameToAgent_[conf->name] = agent;
  agentToName_[agent] = conf->name;
  nameToAgentLock_.unlock();

  //采集代理添加设备并自动启动采集
  ret = agent->InitAddBoard(boardInfo);
  // 兼容原来插件
  if (ret == NOT_EXIST_ERROR) {
    ret = agent->AddBoard(boardInfo);
  }
  if (ret != SUCCESS_X) {
    Error("InitAddBoard agentName:{} board:{} failed:{}", conf->name,
          boardInfo.resource_id, getErrMsg(ret));
    return ret;
  }
  Info("InitAddBoard agentName:{} board:{} success", conf->name,
       boardInfo.resource_id);
  //构建测点与采集代理映射关系
#ifdef LIBGO
  std::lock_guard<co_mutex> lock(resToAgentLock_);
#else
  std::lock_guard<std::mutex> lock(resToAgentLock_);
#endif
  auto it = resToAgent_.find(boardInfo.resource_id);
  if (it == resToAgent_.end()) {
    resToAgent_[boardInfo.resource_id] = agent;
  } else if (it->second != agent) {  //不允许同一设备加载到多个采集代理
    Error("AddBoard board:{} to agentName:{} but added to agentName:{} before",
          boardInfo.resource_id, conf->name, findNameByAgent(it->second));
    return AGENT_CROSS_COLLECT_ERROR;
  }

  return SUCCESS_X;
}

int CollectApp::startCollectAfterInit() {
  nameToAgentLock_.lock();
  int ret = NOT_EXIST_ERROR;
  auto it = agentToName_.begin();
  for (; it != agentToName_.end(); ++it) {
    ret = it->first->StartCollectAfterInit();
  }
  nameToAgentLock_.unlock();
  return ret;
}

int CollectApp::updateBoard(const std::string& resID,
                            std::shared_ptr<Agent> agent) {
  //获取CMDB信息

  std::shared_ptr<resource::IBoardItem> bi;
  bi = resource::ResourceHelper::getHelper()
           .getResource()
           ->QueryBoardByResourceID(resID);
  if (bi == nullptr) {
    Error("QueryBoardByResourceID board:{} failed:{}", resID,
          getErrMsg(RESOURCE_GET_ERROR));
    return RESOURCE_GET_ERROR;
  }
  //删除调试设备
  resToAgentLock_.lock();
  std::list<std::string> delList;
  for (auto& res : resToAgent_) {
    if (res.first[0] == 'd') {
      int ret = res.second->DeleteBoard(res.first);
      if (ret == SUCCESS_X) {
        Info("{} agent DeleteBoard resID:{} success", findNameByAgent(agent),
             res.first);
        delList.push_back(res.first);
      } else {
        Error("{} agent DeleteBoard resID:{} failed:{}", findNameByAgent(agent),
              res.first, getErrMsg(ret));
      }
    }
  }
  for (auto& d : delList) {
    resToAgent_.erase(d);
  }
  resToAgentLock_.unlock();

  //如果参数传入Agent则直接用之，否则根据设备ID找相应的Agent
  int ret = 0;
  if (agent == nullptr) {
    agent = findAgentByResourceID(resID);
    if (agent == nullptr) {
      Info("findAgentByResourceID board:{} return null, try to addBoard",
           resID);

      //如果找不到Agent，说明此设备为新加载设备，调用addBoard接口
      ret = addBoard(bi);
      if (ret != SUCCESS_X) {
        Error("addBoard board:{} failed:{}", resID, getErrMsg(ret));
      }
      return ret;
    }
    //判断是否更改了协议
    std::string NewAgentName;
    std::unordered_map<std::string, std::string> protocol_param;
    util::SplitStringToMap(bi->GetProtocol(), ";", "=", protocol_param);
    auto it = protocol_param.find("protocol");
    pluginMgr_->GetAgentName(it->second, NewAgentName);
    //判断是否虚拟设备
    if (bi->GetVirtual()) {
      pluginMgr_->GetAgentName("virtual", NewAgentName);
    }

    if (findNameByAgent(agent) != NewAgentName) {
      //先删除
      ret = deleteBoard(resID);
      if (ret != SUCCESS_X) {
        Error("deleteBoard board:{} failed:{}", resID, getErrMsg(ret));
      }
      //再添加
      ret = addBoard(bi);
      if (ret != SUCCESS_X) {
        Error("addBoard board:{} failed:{}", resID, getErrMsg(ret));
      }
      return ret;
    }
  }

  //构建BoardInfo
  BoardInfo boardInfo;
  AgentConf* conf;
  Info("ResourceID:{}", bi->GetResourceID());
  Info("BoardType:{}", bi->GetBoardType());
  Info("IsCollect:{}", bi->GetIsCollect());
  Info("LimitInterval:{}", bi->GetLimitInterval());
  Info("Name:{}", bi->GetName());
  Info("Protocol:{}", bi->GetProtocol());
  Info("StatusRule:{}", bi->GetStatusRule());
  Info("Transfer:{}", bi->GetTransfer());
  Info("IsVirtual:{}", bi->GetVirtual());
  ret = constructBoardInfo(bi, boardInfo, conf);
  if (ret != SUCCESS_X) {
    Error("constructBoardInfo failed");
    return ret;
  }

  //调用Agent的更新设备接口
  ret = agent->UpdateBoard(boardInfo);
  if (ret != SUCCESS_X) {
    Error("{} agent UpdateBoard board:{} failed:{}", findNameByAgent(agent),
          resID, getErrMsg(ret));
  } else {
    Info("{} agent UpdateBoard board:{} success", findNameByAgent(agent),
         resID);
  }
  return ret;
}

int CollectApp::synUpdateBoard(
    const std::shared_ptr<resource::IBoardItem>& bi) {
  //获取CMDB信息

  if (bi == nullptr) {
    Error("synUpdateBoard board is NULL");
    return RESOURCE_GET_ERROR;
  }
  //删除调试设备
  resToAgentLock_.lock();
  std::list<std::string> delList;
  for (auto& res : resToAgent_) {
    if (res.first[0] == 'd') {
      int ret = res.second->DeleteBoard(res.first);
      if (ret == SUCCESS_X) {
        Info("{} agent DeleteBoard resID:{} success",
             findNameByAgent(res.second), res.first);
        delList.push_back(res.first);
      } else {
        Error("{} agent DeleteBoard resID:{} failed:{}",
              findNameByAgent(res.second), res.first, getErrMsg(ret));
      }
    }
  }
  for (auto& d : delList) {
    resToAgent_.erase(d);
  }
  resToAgentLock_.unlock();

  //如果参数传入Agent则直接用之，否则根据设备ID找相应的Agent
  int ret = 0;
  auto resID = bi->GetResourceID();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    Info("findAgentByResourceID board:{} return null, try to addBoard", resID);

    //如果找不到Agent，说明此设备为新加载设备，调用addBoard接口

    ret = addBoard(bi);
    if (ret != SUCCESS_X) {
      Error("addBoard board:{} failed:{}", resID, getErrMsg(ret));
    }

    return ret;
  }
  //判断是否更改了协议
  std::string NewAgentName;
  std::unordered_map<std::string, std::string> protocol_param;
  util::SplitStringToMap(bi->GetProtocol(), ";", "=", protocol_param);
  auto it = protocol_param.find("protocol");
  pluginMgr_->GetAgentName(it->second, NewAgentName);
  //判断是否虚拟设备
  if (bi->GetVirtual()) {
    pluginMgr_->GetAgentName("virtual", NewAgentName);
  }
  if (findNameByAgent(agent) != NewAgentName) {
    //先删除
    ret = deleteBoard(resID);
    if (ret != SUCCESS_X) {
      Error("deleteBoard board:{} failed:{}", resID, getErrMsg(ret));
    }
    //再添加
    ret = addBoard(bi);

    if (ret != SUCCESS_X) {
      Error("addBoard board:{} failed:{}", resID, getErrMsg(ret));
    }
    return ret;
  }

  //构建BoardInfo
  BoardInfo boardInfo;
  AgentConf* conf;
  ret = constructBoardInfo(bi, boardInfo, conf);
  if (ret != SUCCESS_X) {
    Error("constructBoardInfo failed");
    return ret;
  }

  //调用Agent的更新设备接口
  ret = agent->UpdateBoard(boardInfo);
  if (ret != SUCCESS_X) {
    Error("{} agent UpdateBoard board:{} failed:{}", findNameByAgent(agent),
          resID, getErrMsg(ret));
  } else {
    Info("{} agent UpdateBoard board:{} success", findNameByAgent(agent),
         resID);
  }
  return ret;
}

int CollectApp::deleteBoard(const std::string& resID) {
  int ret = SUCCESS_X;
  //调用Agent接口
  auto ag = findAgentByResourceID(resID);
  if (ag != nullptr) {
    ret = ag->DeleteBoard(resID);
    if (ret != SUCCESS_X) {
      Error("{} agent DeleteBoard resID:{} failed:{}", findNameByAgent(ag),
            resID, getErrMsg(ret));
      return ret;
    }
  }

  //删除设备ID与采集代理映射关系
  resToAgentLock_.lock();
  resToAgent_.erase(resID);
  resToAgentLock_.unlock();
  {
    std::lock_guard<std::mutex> guard_(devToSpotsLock_);
    devToSpots_.erase(resID);
  }

  return SUCCESS_X;
}

int CollectApp::constructBoardInfo(
    const std::shared_ptr<resource::IBoardItem>& boardIn, BoardInfo& boardOut,
    AgentConf*& conf) {
  //从CMDB获取的设备配置信息转成Agent内部结构
  int ret = resource::BoardItemToBoardInfo(boardIn, boardOut);
  if (ret != SUCCESS_X) {
    Error("BoardItemToBoardInfo board:{} failed:{}", boardIn->GetResourceID(),
          getErrMsg(ret));
    return ret;
  }

  //根据协议类型确定采集代理名称
  std::string agentName;
  ret = pluginMgr_->GetAgentName(boardOut.protocol, agentName);
  if (ret != SUCCESS_X) {
    Error("GetAgentName protocol:{} failed:{}", boardOut.protocol,
          getErrMsg(ret));
    return ret;
  }

  //根据采集代理名称找到对应的采集代理配置
  conf = pluginMgr_->GetAgentConf(agentName);
  if (conf == nullptr) {
    //清除protocol与agentname的缓存，避免更新协议文件后获取到错误的映射关系
    pluginMgr_->DeleteProtoToAgentCache(boardOut.protocol);
    Error("GetAgentConf cannot find AgentConf of {}", agentName);
    return NOT_EXIST_ERROR;
  }

  boardOut.driver = conf->plugin;
  return SUCCESS_X;
}

std::shared_ptr<Agent> CollectApp::createAgent(const std::string& agentName,
                                               bool& newFlag) {
  {  //已经创建过Agent，直接返回
#ifdef LIBGO
    std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
    std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
    auto it = nameToAgent_.find(agentName);
    if (it != nameToAgent_.end()) {
      return it->second;
    }
  }

  //未创建过则创建采集代理
  std::shared_ptr<Agent> agent = std::make_shared<Agent>();
  int ret = pluginMgr_->CreateAgent(agentName, agent);
  if (ret != SUCCESS_X) {
    Error("CreateAgent agentName:{} failed:{}", agentName, getErrMsg(ret));
    return nullptr;
  } else {
    Info("CreateAgent agentName:{} success", agentName);
    newFlag = true;
    return agent;
  }
}

int CollectApp::initAgent(const std::shared_ptr<Agent>& agent,
                          const AgentConf* conf) {
  //创建数据中转站并初始化
  ISouthPlatform* pl;
  if (conf->path == "local") {
    SouthDataTransitLocal* dt = SouthDataTransitLocal::Instance();
    dt->Init(this, &(cfg_->datatransit));
    pl = dt;
#ifdef GRPC
  } else if (conf->path == "remote") {
    SouthDataTransitRemote* dt = SouthDataTransitRemote::Instance();
    dt->Init(this, &(cfg_->datatransit));
    pl = dt;
#endif
  } else {
    Error("create path:{} datatransit failed:path is not local or remote",
          conf->path);
    return PARAMS_ERROR;
  }

  //初始化采集代理
  int ret = agent->InitDrv(pl);
  if (ret != SUCCESS_X) {
    Error("InitDrv agentName:{} failed:{}", conf->name, getErrMsg(ret));
  } else {
    Info("InitDrv agentName:{} success", conf->name);
  }
  return ret;
}

std::shared_ptr<Agent> CollectApp::findAgentByResourceID(
    const std::string& resourceID) {
  if (resourceID.empty()) return nullptr;
  std::string devID = resourceID;
  if (resourceID[0] != 'd') {
    devID = util::GetDeviceIDByResourceID(resourceID);
    if (devID.empty()) return nullptr;
  }

#ifdef LIBGO
  std::lock_guard<co_mutex> lock(resToAgentLock_);
#else
  std::lock_guard<std::mutex> lock(resToAgentLock_);
#endif
  auto it = resToAgent_.find(devID);
  if (it == resToAgent_.end()) {
    return nullptr;
  }
  return it->second;
}

std::string CollectApp::findNameByAgent(const std::shared_ptr<Agent>& agent) {
  if (agent == nullptr) {
    return "";
  }

#ifdef LIBGO
  std::lock_guard<co_mutex> lock(nameToAgentLock_);
#else
  std::lock_guard<std::mutex> lock(nameToAgentLock_);
#endif
  auto it = agentToName_.find(agent);
  if (it == agentToName_.end()) {
    return "";
  }
  return it->second;
}

int CollectApp::groupResourceIDsByAgent(
    const std::vector<std::string>& ids,
    std::unordered_map<std::shared_ptr<Agent>, std::vector<std::string>>&
        agentToResIDs) {
  for (auto& id : ids) {
    auto agent = findAgentByResourceID(id);
    if (agent == nullptr) {
      continue;
    }

    auto it = agentToResIDs.find(agent);
    if (it == agentToResIDs.end()) {
      agentToResIDs[agent] = std::vector<std::string>();
      it = agentToResIDs.find(agent);
    }
    it->second.emplace_back(id);
  }
  return SUCCESS_X;
}

int CollectApp::addTask(std::string resId, DeviceChangeTaskType taskType) {
  std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);
  bool find_flag = false;
  for (auto i = updateFailQueue_->begin(); i != updateFailQueue_->end();) {
    if ((*i).first != resId) {
      i++;
      continue;
    }
    if ((*i).second == taskType) {
      i++;
      find_flag = true;
      continue;
    }
    i = updateFailQueue_->erase(i);
  }

  if (!find_flag) {
    bool flag = false;
    if (updateFailQueue_->size() <
        static_cast<size_t>(cfg_->agent_manager.failQueue.capacity)) {
      updateFailQueue_->emplace_back(std::make_pair(resId, taskType));
      flag = true;
    } else {
      flag = false;
    }
    if (!flag) {  //队列满，需检查CMDB服务
      Error("updateBoard TryPush resID:{} failed:queue is full", resId);
    }
  }

  return SUCCESS_X;
}

int CollectApp::addUpdateFailToTask(std::string resId) {
  std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);

  for (auto i = updateFailQueue_->begin(); i != updateFailQueue_->end(); i++) {
    if ((*i).first == resId) {
      return SUCCESS_X;
    }
  }

  bool flag = false;
  if (updateFailQueue_->size() <
      static_cast<size_t>(cfg_->agent_manager.failQueue.capacity)) {
    updateFailQueue_->emplace_back(std::make_pair(resId, DEVICE_UPDATE));
    flag = true;
  } else {
    flag = false;
  }

  if (!flag) {  //队列满，需检查CMDB服务
    Info("updateBoard TryPush resID:{} failed:queue is full", resId);
  }

  return SUCCESS_X;
}

bool CollectApp::checkSpotValueIsSend(const SpotValue& sv, bool isBoard) {
  if (sv.status == XbrotherStatus::UnKown) {
    return false;
  }

  //取代功能
  auto sv_cp = sv;
  // if (isSubstituted(sv_cp)) {
  substitute(sv_cp);
  // }

  auto it = snapshotSpotValues_.find(sv.resource_id);
  if (it == snapshotSpotValues_.end()) {
    auto snap_sv = std::make_shared<SpotValue>(sv);
    {
      std::lock_guard<std::mutex> lock_(snapshotLock_);
      snapshotSpotValues_[sv.resource_id] = snap_sv;
    }

    std::vector<std::string> id_vec;
    xbrother::util::SplitString(sv.resource_id, "_", id_vec);
    if (id_vec.size() > 1) {
      std::string board_id = id_vec[0] + "_" + id_vec[1];
      std::string full_stand_id = board_id + "_" + sv.standard_id;
      standIdToResourceId_[full_stand_id] = sv.resource_id;
    }
  }

  it = snapshotSpotValues_.find(sv.resource_id);
  if (it == snapshotSpotValues_.end()) {
    return false;
  }

  auto svPtr = it->second;
  if (isBoard && sv_cp.status != svPtr->status) {
    boardPusNum_[sv.resource_id] = 3;
  }
  if (sv_cp.timestamp - svPtr->timestamp > cfg_->publish.pushInterval ||
      sv_cp.status != svPtr->status || sv_cp.value.compare(svPtr->value) != 0 ||
      sv_cp.quality != svPtr->quality ||
      sv_cp.status ==
          XbrotherStatus::
              StopCollect || (isBoard && boardPusNum_[sv.resource_id] > 0)) {  //停止采集时，各类数据均不更新，又周期补齐
    svPtr->value = sv_cp.value;
    svPtr->status = sv_cp.status;
    svPtr->timestamp = sv_cp.timestamp;
    svPtr->time_ms = sv_cp.time_ms;
    svPtr->quality = sv_cp.quality;
    svPtr->labels = sv_cp.labels;
    svPtr->collect_ms = sv_cp.collect_ms;
    if (isBoard) {
      boardPusNum_[sv.resource_id]--;
    }
    return true;
  }
  return false;
}

int CollectApp::delBoardSpotValues(std::string resourceID) {
  std::lock_guard<std::mutex> lock_(snapshotLock_);
  auto it = snapshotSpotValues_.begin();
  while (it != snapshotSpotValues_.end()) {
    if (it->first.compare(0, resourceID.size(), resourceID) == 0) {
      it = snapshotSpotValues_.erase(it);
    } else {
      it++;
    }
  }
  return SUCCESS_X;
}

void CollectApp::initSubstituteConfig() {
  std::string file_path = cfg_->substitute.path;
  nlohmann::json js;
  if (access(file_path.c_str(), F_OK) != 0) {
    Info("Substitute config file do not exist,skip init Substitute");
  } else {
    std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
    try {
      std::ifstream(file_path) >> js;
      for (const auto& cfg : js["substitutes"]) {
        auto sub = std::make_shared<SubstituteConfig>();
        sub->board_id_ = cfg["board_id"];
        sub->spot_id_ = cfg["spot_id"];
        sub->substitute_quality_ = cfg["substitute_quality"];
        sub->substitute_time_ = cfg["substitute_time"];
        sub->substitute_value_ = cfg["substitute_value"];
        spotToSubstitute_.emplace(sub->spot_id_, sub);
      }
    } catch (const std::exception& e) {
      Error("error:{} when parsing json of substitute config", e.what());
    }
    Info("Substitute Config size:{}", spotToSubstitute_.size());
  }
  Info("Substitute init success");
}

bool CollectApp::isSubstituted(const SpotValue& sv) {
  std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);
  auto kv = spotToSubstitute_.find(sv.resource_id);
  if (kv != spotToSubstitute_.end() && kv->second->substitute_switch_ == true) {
    return true;
  }
  return false;
}

bool CollectApp::substitute(SpotValue& sv) {
  if (!isSubstituted(sv)) return false;

  std::lock_guard<std::mutex> lock_(spotToSubstituteLock_);

  auto kv = spotToSubstitute_.find(sv.resource_id);
  if (kv != spotToSubstitute_.end()) {
    sv.value = kv->second->substitute_value_;
    sv.status = XbrotherStatus::Normal;
    sv.quality = kv->second->substitute_quality_;
    sv.time_ms = kv->second->substitute_time_;
    sv.timestamp = sv.time_ms / 1000;
    sv.reserve3 = kv->second->substitute_source_;
    return true;
  }
  return false;
}

// int CollectApp::getSpotValue(const std::vector<std::string>& ids,
// std::vector<SpotValue>& values) {
//   for (auto& id : ids) {
//     if (snapshotSpotValues_.count(id) != 0) {
//       values.push_back(*(snapshotSpotValues_.at(id)));
//     }
//   }
//   return SUCCESS_X;
// }

IApp* CreateApp() { return CollectApp::GetInstance(); }

int CollectApp::SetSpotStatus(const std::string& spotId,
                              const XbrotherStatus& status) {
  if (spotId.empty()) return NOT_EXIST_ERROR;
  m_mapSpotStatus[spotId] = status;
  return SUCCESS_X;
}

int CollectApp::GetSpotStatus(const std::string& spotId,
                              XbrotherStatus& status) {
  auto it = m_mapSpotStatus.find(spotId);
  if (it == m_mapSpotStatus.end()) return NOT_EXIST_ERROR;
  status = it->second;
  return SUCCESS_X;
}

int CollectApp::RemoveStatus(const std::string& spotId) {
  auto it = m_mapSpotStatus.find(spotId);
  if (it != m_mapSpotStatus.end()) m_mapSpotStatus.erase(it);
  return SUCCESS_X;
}

void CollectApp::initCapCmdConfig() {
  std::string file_path = cfg_->capCmd.path;
  nlohmann::json js;
  if (access(file_path.c_str(), F_OK) != 0) {
    Info("CapCmd config file do not exist,skip init CapCmd");
  } else {
    try {
      std::ifstream(file_path) >> js;
      for (const auto& cfg : js["capCmd"]) {
        auto cap = std::make_shared<CapCmdConfig>();
        cap->res_id_ = cfg["res_id"];
        cap->ip_addr_ = cfg["ip_addr"];
        cap->port_ = cfg["port"];
        cap->duration_ = cfg["duration"];
        cap->file_size_ = cfg["file_size"];
        cap->only_abnormal_ = cfg["only_abnormal"];
        cap->recycle_capture_ = cfg["recycle_capture"];
        cap->mode_ = cfg["mode"];
        cap->status_ = cfg["status"];
        cap->commands_ = cfg["commands"];
        cap->file_path_ = cfg["file_path"];
        capCmdConfig_.emplace(cap->res_id_, cap);
      }
    } catch (const std::exception& e) {
      Error("error:{} when parsing json of capCmd config", e.what());
    }
    Info("capCmd Config size:{}", capCmdConfig_.size());
  }
  Info("capCmd init success");
}

bool CollectApp::SaveCapCmdConfig(const TaskInfo* request) {
  auto kv = capCmdConfig_.find(request->resource_id());
  if (kv != capCmdConfig_.end()) {
    kv->second->res_id_ = request->resource_id();
    kv->second->ip_addr_ = request->ip();
    kv->second->port_ = request->port();
    kv->second->duration_ = request->duration();
    kv->second->file_size_ = request->file_size();
    kv->second->only_abnormal_ = request->only_abnormal();
    kv->second->recycle_capture_ = request->recycle_capture();
    kv->second->mode_ = request->mode();
    kv->second->status_ = request->status();
    kv->second->commands_ = request->commands();
    kv->second->file_path_ = request->file_path();
  } else {
    capCmdConfig_[request->resource_id()] = std::make_shared<CapCmdConfig>();
    capCmdConfig_[request->resource_id()]->res_id_ = request->resource_id();
    capCmdConfig_[request->resource_id()]->ip_addr_ = request->ip();
    capCmdConfig_[request->resource_id()]->port_ = request->port();
    capCmdConfig_[request->resource_id()]->duration_ = request->duration();
    capCmdConfig_[request->resource_id()]->file_size_ = request->file_size();
    capCmdConfig_[request->resource_id()]->only_abnormal_ =
        request->only_abnormal();
    capCmdConfig_[request->resource_id()]->recycle_capture_ =
        request->recycle_capture();
    capCmdConfig_[request->resource_id()]->mode_ = request->mode();
    capCmdConfig_[request->resource_id()]->status_ = request->status();
    capCmdConfig_[request->resource_id()]->commands_ = request->commands();
    capCmdConfig_[request->resource_id()]->file_path_ = request->file_path();
  }

  // 持久化保存
  if (cfg_->capCmd.persist && !cfg_->capCmd.path.empty()) {
    nlohmann::json js;
    nlohmann::json jsCapCmdConfig = nlohmann::json::array();
    for (const auto& s : capCmdConfig_) {
      nlohmann::json jsTemp;
      jsTemp["res_id"] = s.second->res_id_;
      jsTemp["ip_addr"] = s.second->ip_addr_;
      jsTemp["port"] = s.second->port_;
      jsTemp["duration"] = s.second->duration_;
      jsTemp["file_size"] = s.second->file_size_;
      jsTemp["only_abnormal"] = s.second->only_abnormal_;
      jsTemp["recycle_capture"] = s.second->recycle_capture_;
      jsTemp["mode"] = s.second->mode_;
      jsTemp["status"] = s.second->status_;
      jsTemp["commands"] = s.second->commands_;
      jsTemp["file_path"] = s.second->file_path_;
      jsCapCmdConfig.push_back(jsTemp);
    }
    js["capCmd"] = jsCapCmdConfig;
    int subLen = cfg_->capCmd.path.find_last_of("/");
    std::string cfgPath = cfg_->capCmd.path.substr(0, subLen);
    if (access(cfgPath.c_str(), F_OK) != 0) {
      if (createDir(cfgPath.c_str(), 0755) != 0) {
        Error("fail to create Capcmd config path {}", cfgPath);
        return false;
      }
    }
    try {
      std::ofstream of(cfg_->capCmd.path);
      of << js;
      of.close();
    } catch (const std::exception& e) {
      Error("write capCmdConfig failed , err:{}", e.what());
      return false;
    }
    Info("write capCmdConfig success");
  }
  return true;
}

void CollectApp::SetCapParamFromHttp(std::string& params,
                                     const TaskInfo* request) {
  if (request->mode() == CaptureMode::CAPTURE_LOCAL_STORAGE) {
    params += "file_size=" + std::to_string(request->file_size()) + ";";
    params += "file_path=" + request->file_path() + ";";
  } else if (request->mode() == CaptureMode::CAPTURE_REMOTE_STORAGE) {
    params += "ip=" + request->ip() + ";";
    params += "port=" + std::to_string(request->port()) + ";";
  }
  params += "status=" + std::to_string(request->status()) + ";";
  params += "commands=" + request->commands() + ";";
  params += "duration=" + std::to_string(request->duration()) + ";";
  // 是否抓取异常数据，1：抓取，0：不抓取
  params += "only_abnormal=" + std::to_string(request->only_abnormal()) + ";";
  // 是否循环抓取数据，1：循环抓取，0：不循环抓取
  params +=
      "recycle_capture=" + std::to_string(request->recycle_capture()) + ";";
  params += "mode=" + std::to_string(request->mode());

  Info("set capcmd cfg from http, params {}", params);
}

void CollectApp::SetCapParamFromLoad(std::string& params,
                                     const std::shared_ptr<CapCmdConfig>& cfg) {
  if (cfg->mode_ == CaptureMode::CAPTURE_LOCAL_STORAGE) {
    params += "file_size=" + std::to_string(cfg->file_size_) + ";";
    params += "file_path=" + cfg->file_path_ + ";";
  } else if (cfg->mode_ == CaptureMode::CAPTURE_REMOTE_STORAGE) {
    params += "ip=" + cfg->ip_addr_ + ";";
    params += "port=" + std::to_string(cfg->port_) + ";";
  }
  params += "duration=" + std::to_string(cfg->duration_) + ";";
  params += "status=" + std::to_string(cfg->status_) + ";";
  params += "commands=" + cfg->commands_ + ";";
  // 是否抓取异常数据，1：抓取，0：不抓取
  params += "only_abnormal=" + std::to_string(cfg->only_abnormal_) + ";";
  // 是否循环抓取数据，1：循环抓取，0：不循环抓取
  params += "recycle_capture=" + std::to_string(cfg->recycle_capture_) + ";";
  params += "mode=" + std::to_string(cfg->mode_);

  Info("set capcmd cfg from cfg loadded, params {}", params);
}

void CollectApp::InvokeCapture() {
  if (!capCmdConfig_.empty()) {
    std::string params;
    int ret = 0;
    std::string res;
    // 遍历设备启动采集抓包
    for (const auto& cfg : capCmdConfig_) {
      auto agent = findAgentByResourceID(cfg.first);
      if (agent == nullptr) {
        Info("dev agent {} is nullptr", cfg.first);
        continue;
      }
      if (cfg.second != nullptr) {
        SetCapParamFromLoad(params, cfg.second);
        if (cfg.second->status_ == CaptureStatus::CAPTURE_STATUS_START) {
          ret = agent->AdvancedRPC(cfg.first, "capture/start", params, res);
        } else if (cfg.second->status_ == CaptureStatus::CAPTURE_STATUS_STOP) {
          ret = agent->AdvancedRPC(cfg.first, "capture/stop", params, res);
        } else {
          Error("status:{} failed:wrong params", cfg.second->status_);
        }
        if (ret != SUCCESS_X) {
          Error("{} agent AdvancedRPC resID:{} status:{} params:{} failed:{}",
                findNameByAgent(agent), cfg.first, cfg.second->status_, params,
                getErrMsg(ret));
        }
      }
    }
  }
}

}  // namespace xboard
}  // namespace xbrother
