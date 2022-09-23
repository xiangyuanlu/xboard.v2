#include "internal/app/collect/collect_app.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "configs/config_json.h"
#include "internal/app/collect/south_datatransit_impl.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/platform/platform.h"
#include "internal/pkg/util/valuetrans.h"
#include "pkg/cmdbapi/resource_helper.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
using internal::pkg::proto::collect::DriverDebug;
using internal::pkg::proto::collect::TestOpItem;

//抓包状态，0停止抓包，1启动抓包
enum CaptureStatus : unsigned char {
  CAPTURE_STATUS_STOP,
  CAPTURE_STATUS_START
};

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
      appmgr_(nullptr) {}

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
  if (!pluginMgr_ ||
      SUCCESS_X != (ret = pluginMgr_->Init(cfg_->agent_manager.agents,
                                           cfg_->agent_manager.protocol_path,
                                           cfg_->agent_manager.plugin_path))) {
    Error("agent plugin manager init failed:{}", getErrMsg(ret));
    return PLUGIN_INIT_ERROR;
  }

  Info("agent plugin manager init succes");
  //初始化渲染参数
  // ret = initUiToSchema();
  // if (ret != SUCCESS_X) {
  //   Error("init Ui To Schema failed:{}", getErrMsg(ret));
  //   return ret;
  // }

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
  Info("updateFailQueue init success");
  return SUCCESS_X;
}

int CollectApp::Start() {
  if (!isStarted) {
    //队列变更设备函数
    auto updateBoardFunc = [&] {
      bool flag = false;
      std::string resID;
      int ret = 0;
      bool getAllBoards = false;
      Info("thread started succes for update board");

      // testClass dt;
      // SouthDataTransitLocal* pl = SouthDataTransitLocal::Instance();
      // pl->Init(this, &(cfg_->datatransit));
      // dt.Init(pl, cfg_->agent_manager.plugin_path);

      while (collect_main_thread_status_) {
        if (!getAllBoards) {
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
          getAllBoards = true;
          // Test
          // std::shared_ptr<resource::BoardItem> bb =
          //     std::make_shared<resource::BoardItem>();
          // bb->resource_id = "0_101";  //设备测点ID
          // bb->name = "61850Test";     //设备名
          // bb->board_type = "2.4.17.2022.1.2.15";
          // bb->is_collect = 1;         //采集状态
          // bb->limit_interval = 1000;  //命令间隔
          // bb->protocol =
          //     "protocol=iec61850;instance=01;version=1;community=public;"
          //     "localpath=/"
          //     "COMTRADE;remotepath=/COMTRADE/;comtrade_interval=5000;";
          // //协议类型
          // bb->transfer =
          //     "ip1=192.168.33.236;ip2=192.168.33.236;port=102;timeout="
          //     "4000";                                 // IO参数
          // bb->status_rule = "status_rule=1;param=3";  //中断策略规则
          // Info("addBoard board:{} start");
          // ret = addBoard(bb);
          // Info("addBoard board:{} success", bb->GetResourceID());
          // continue;
          //转成设备列表
          std::vector<std::shared_ptr<resource::IBoardItem>> boards;
          bis->GetBoardItems(boards);
          Info("cmdb ResourceHelper GetAllBoards return {} boards",
               boards.size());
          //启动采集代理，加载设备准备采集
          for (auto& board : boards) {
            ret = addBoard(board);
            if (ret == SUCCESS_X) {
              Info("addBoard board:{} success", board->GetResourceID());
            } else {
              Error("addBoard board:{} failed", board->GetResourceID());
              //              return ret;
            }
          }
        }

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

        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        {
          std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);
          if (updateFailQueue_->empty()) {
            continue;
          }
          task = updateFailQueue_->front();
          updateFailQueue_->pop_front();
        }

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
    SpotValue_Agent2Proto(spot, sv);
  }

  return ret;
}

int CollectApp::GetValueKE(const ResourceID* request,
                           GetValueKEResp* response) {
  const std::string& resID = request->resource_id();
  std::shared_ptr<std::unordered_set<std::string>> spotList;
  if (devToSpots_.find(resID) != devToSpots_.end()) {
    spotList = devToSpots_[resID];
  } else {
    Error("device:{} is not exist!,size:{}", resID, devToSpots_.size());

    return AGENT_BOARD_ERROR;
  }

  //返回结果

  for (const auto& spotId : *spotList) {
    if (snapshotSpotValues_.find(spotId) == snapshotSpotValues_.end()) {
      Error("There is no value  for  {}", spotId);

      continue;
    }
    auto spot = snapshotSpotValues_[spotId];
    internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
    SpotValue_Agent2Proto(*spot, sv);

    if (isV3_) {
      sv->set_resource_id(resID + "_" + std::to_string(spot->id));
    } else {
      sv->set_resource_id(spot->resource_id);
    }
  }

  return SUCCESS_X;
}

int CollectApp::GetDebug(const ResourceDebugID* request, CommonMsg* response) {
  //定位到Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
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

  if (isV3_) {
    //解析返回数据
    std::shared_ptr<DebugResp> resp = std::make_shared<DebugResp>();
    xpack::json::decode(logs, *resp);
    for (auto& commond : resp->data.commands) {
      for (auto& spot : commond.spots) {
        spot.resource_id = resp->data.resource_id + "_" + spot.id;
      }
    }
    logs = xpack::json::encode(*resp);
  }

  //返回结果
  response->set_data(logs);
  return 0;
}

int CollectApp::GetSpot(const ResourceID* request, GetSpotResp* response) {
  return 0;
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
      info->set_error_code(0);
    }
  }
  if (response->data().empty()) return AGENT_BOARD_ERROR;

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
                          PostValueResp* response) {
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
      internal::pkg::proto::common::SpotValue* sv = response->add_spots();
      SpotValue_Agent2Proto(spot, sv);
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
  if (devToSpots_.find(resID) == devToSpots_.end()) return AGENT_BOARD_ERROR;

  for (auto& spotID : needSpots) {
    //只提取需要的测点值
    if (snapshotSpotValues_.find(spotID) == snapshotSpotValues_.end()) {
      Error("There is no value  for  {}", spotID);
      continue;
    }

    auto spot = snapshotSpotValues_[spotID];

    internal::pkg::proto::common::SpotValueKE* sv = response->add_spots();
    SpotValue_Agent2Proto(*spot, sv);
    if (isV3_) {
      sv->set_resource_id(resID + "_" + std::to_string(spot->id));
    } else {
      sv->set_resource_id(spot->resource_id);
    }
  }

  return SUCCESS_X;
}

int CollectApp::PostStatus(const PostStatusReq* request, Empty* response) {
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
  if (agentToResIDs.empty()) {
    Error(" maybe device:{} did not load or device do not exit! ",
          ids.empty() ? 0 : ids[0]);
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  const bool& is_collect = request->is_collect() != 0;
  for (auto& pair : agentToResIDs) {
    if (is_collect) {  //只修改采集状态
      ret = pair.first->StartBoardCollect(pair.second);
    } else {  //只修改采集状态
      ret = pair.first->StopBoardCollect(pair.second);
    }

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
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  int ret = agent->Control(boardID, spot_id, value);
  if (ret != SUCCESS_X) {
    Error("{} agent Control spot_id:{} failed:{}", findNameByAgent(agent),
          spot_id, getErrMsg(ret));
  }
  return ret;
}

int CollectApp::PostDevice(const ResourceIDs* request, Empty* response) {
  int ret = 0;
  std::string resID;
  int size = request->resource_id_size();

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

    ret = SUCCESS_X;
#endif
  }

  return ret;
}

int CollectApp::PostTask(const TaskInfo* request, Empty* response) {
  //定位Agent
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    return AGENT_BOARD_ERROR;
  }

  //构造参数
  std::string params, res;
  const int& status = request->status();
  if (request->ip().empty()) {
    params += "status=" + std::to_string(status) + ";";
    params += "commands=" + request->commands() + ";";
    params += "file_size=" + std::to_string(request->file_size()) + ";";
    params += "file_path=" + request->file_path() + ";";
  } else {
    params += "ip=" + request->ip() + ";";
    params += "port=" + std::to_string(request->port()) + ";";
    params += "duration=" + std::to_string(request->duration()) + ";";
    params += "status=" + std::to_string(status) + ";";
    params += "commands=" + request->commands() + ";";
  }
  //调用Agent接口
  int ret = 0;
  if (status == CAPTURE_STATUS_START) {
    ret = agent->AdvancedRPC(resID, "capture/start", params, res);
  } else if (status == CAPTURE_STATUS_STOP) {
    ret = agent->AdvancedRPC(resID, "capture/stop", params, res);
  } else {
    Error("status:{} failed:wrong params", status);
    return PARAMS_ERROR;
  }

  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} status:{} params:{} failed:{}",
          findNameByAgent(agent), resID, status, params, getErrMsg(ret));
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
int CollectApp::VirtualType(const VirtualTypeReq* request,
                            CommonMsg* response) {
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res;
  int ret = agent->AdvancedRPC(resID, request->operate(),
                               std::to_string(request->data().type()), res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
          findNameByAgent(agent), resID, request->operate(),
          request->data().type(), getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_data(res);
  return ret;
}
int CollectApp::VirtualStatu(const VirtualStatuReq* request,
                             CommonMsg* response) {
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res;
  int ret = agent->AdvancedRPC(resID, request->operate(),
                               std::to_string(request->data().status()), res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
          findNameByAgent(agent), resID, request->data().status(),
          getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_data(res);
  return ret;
}
///////////
int CollectApp::VirtualSet(const VirtualSetReq* request, CommonMsg* response) {
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res, params;
  params = "lower_limit=" + std::to_string(request->data().lower_limit()) +
           ";" +
           "upper_limit=" + std::to_string(request->data().upper_limit()) +
           ";" + "spot_id=" + request->data().spot_id() + ";";
  int ret = agent->AdvancedRPC(resID, request->operate(), params, res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
          findNameByAgent(agent), resID, params, getErrMsg(ret));
    return ret;
  }

  //返回结果
  response->set_data(res);
  return ret;
}
int CollectApp::VirtualReset(const VirtualResetReq* request,
                             CommonMsg* response) {
  const std::string& resID = request->resource_id();
  auto agent = findAgentByResourceID(resID);
  if (agent == nullptr) {
    return AGENT_BOARD_ERROR;
  }

  //调用Agent接口
  std::string res;
  int ret = agent->AdvancedRPC(resID, request->operate(),
                               request->data().spot_id(), res);
  if (ret != SUCCESS_X) {
    Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
          findNameByAgent(agent), resID, request->data().spot_id(),
          getErrMsg(ret));

    return ret;
  }

  //返回结果
  response->set_data(res);
  return ret;
}
// int CollectApp::PostDevicePrivate(const PostDevicePrivateReq* request,
// CommonMsg* response) {
//   //定位Agent
//   const std::string& resID = request->resource_id();
//   auto agent = findAgentByResourceID(resID);
//   if (agent == nullptr) {
//     return AGENT_BOARD_ERROR;
//   }

//   //调用Agent接口
//   std::string res;
//   int ret = agent->AdvancedRPC(resID, request->operate(), request->data(),
//   res); if (ret != SUCCESS_X) {
//     Error("{} agent AdvancedRPC resID:{} operate:{} params:{} failed:{}",
//     findNameByAgent(agent), resID, request->operate(), request->data(),
//     getErrMsg(ret)); return ret;
//   }

//   //返回结果
//   response->set_data(res);
//   return ret;
// }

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
  return SUCCESS_X;
}

int CollectApp::GetConfigUI(const GetConfigUiReq* request,
                            GetConfigUiResp* response) {
  std::string protocolName = request->protocol();
  std::string protocolPath =
      cfg_->agent_manager.protocol_path + "/" + protocolName + ".json";

  //文件存在？
  if (access(protocolPath.c_str(), F_OK) != 0) {
    Error("{} dosen't exist!", protocolPath);
    return FILE_OPEN_ERROR;
  }
  std::ifstream ifs(protocolPath);
  nlohmann::json jsProto;
  try {
    ifs >> jsProto;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    Error("Serialize {} failed!", protocolPath);
    return FILE_PARSE_ERROR;
  }
  //字段完整？
  if (jsProto.find("transfer") == jsProto.end()) {
    Error("{} dosen't contain \"protocol\" or \"transfer\"", protocolPath);
    return FILE_PARSE_ERROR;
  }
  if (jsAlp.find(protocolName) == jsAlp.end()) {
    Error(" jsAlp dosen't contain {}:", protocolName);
    return FILE_GET_JSON_ERROR;
  }
  response->add_protocol(jsAlp[protocolName].dump());

  for (auto js : jsProto["transfer"]) {
    std::string transferStr = js;
    response->add_transfer(jsTlp[transferStr].dump());
  }

  return 0;
}

int CollectApp::GetConfigUIList(const Empty* request,
                                GetConfigUiResp* response) {
  for (nlohmann::json::iterator it = jsAlp.begin(); it != jsAlp.end(); it++) {
    response->add_protocol(it.value().dump());
  }
  for (nlohmann::json::iterator it = jsTlp.begin(); it != jsTlp.end(); it++) {
    response->add_transfer(it.value().dump());
  }
  return 0;
}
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
  ret = processApp_->Publish(cfg_->publish.valueTopic, data);
  if (ret != SUCCESS_X) {
    Error("Publish to topic:{} failed:{}", cfg_->publish.valueTopic,
          getErrMsg(ret));
  }
#endif

  return ret;
}

int CollectApp::PushValue(const SpotValue& bv,
                          const std::vector<SpotValue>& svs) {
  int ret = 0;

  if (bv.status == XbrotherStatus::UnKown) {
    Error("PublishValue failed:{} status is 255", bv.resource_id);
    return ret;
  }
  //循环svs对比，过滤无变化的测点值
  std::vector<SpotValue> svsNew;
  for (auto& sv : svs) {
    {
      std::lock_guard<std::mutex> guard_(devToSpotsLock_);
      if (devToSpots_.find(bv.resource_id) != devToSpots_.end()) {
        devToSpots_[bv.resource_id]->emplace(sv.resource_id);
      } else {
        devToSpots_[bv.resource_id] =
            std::make_shared<std::unordered_set<std::string>>();
        devToSpots_[bv.resource_id]->emplace(sv.resource_id);
      }
    }

    if (checkSpotValueIsSend(sv)) {
      svsNew.push_back(sv);
    }
  }

  //设备也是一个测点，当设备和测点信息无变化时，就不推送了
  if ((!checkSpotValueIsSend(bv)) && svsNew.size() == 0) {
    return ret;
  }

  if (isV3_) {
    for (auto& sv : svsNew) {
      sv.resource_id = bv.resource_id + "_" + std::to_string(sv.id);
    }
  }

#ifdef PUSHDIRECT
  //开启数据直推，无需序列化，直接调用下游的接口
  ret = processApp_->Publish(cfg_->publish.valueTopic, bv, svsNew);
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

int CollectApp::addBoard(const std::shared_ptr<resource::IBoardItem>& board) {
  //构建设备信息BoardInfo
  BoardInfo boardInfo;
  AgentConf* conf;
  Info("ResourceID:{}", board->GetResourceID(), board->GetBoardType());
  Info("BoardType:{}", board->GetBoardType());
  Info("IsCollect:{}", board->GetIsCollect());
  Info("LimitInterval:{}", board->GetLimitInterval());
  Info("Name:{}", board->GetName());
  Info("Protocol:{}", board->GetProtocol());
  Info("StatusRule:{}", board->GetStatusRule());
  Info("Transfer:{}", board->GetTransfer());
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
  bool find_flag = false;

  std::lock_guard<std::mutex> queLock_(updateFailQueueLock_);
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
      Fatal("updateBoard TryPush resID:{} failed:queue is full", resId);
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
    Fatal("updateBoard TryPush resID:{} failed:queue is full", resId);
  }

  return SUCCESS_X;
}

bool CollectApp::checkSpotValueIsSend(const SpotValue& sv) {
  if (sv.status == XbrotherStatus::UnKown) {
    return false;
  }
  auto it = snapshotSpotValues_.find(sv.resource_id);
  if (it == snapshotSpotValues_.end()) {
    snapshotSpotValues_[sv.resource_id] = std::make_shared<SpotValue>(sv);
    return true;
  }

  auto svPtr = it->second;
  if (sv.timestamp - svPtr->timestamp > cfg_->publish.pushInterval ||
      sv.status != svPtr->status || sv.value.compare(svPtr->value) != 0 ||
      sv.time_ms != svPtr->time_ms || sv.quality != svPtr->quality ||
      sv.labels != svPtr->labels) {
    svPtr->value = sv.value;
    svPtr->status = sv.status;
    svPtr->timestamp = sv.timestamp;
    svPtr->time_ms = sv.time_ms;
    svPtr->quality = sv.quality;
    svPtr->labels = sv.labels;
    return true;
  }
  return false;
}

int CollectApp::delBoardSpotValues(std::string resourceID) {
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

int CollectApp::getSpotValue(const std::vector<std::string>& ids,
                             std::vector<SpotValue>& values) {
  for (auto& id : ids) {
    if (snapshotSpotValues_.count(id) != 0) {
      values.push_back(*(snapshotSpotValues_.at(id)));
    }
  }
  return SUCCESS_X;
}

int CollectApp::initUiToSchema() {
  std::string alpPath = "";
  std::string tlpPath = "";
  if (isV3_) {
    alpPath = "/opt/xbrother/xboard/config/alp_config_ui.json";
    tlpPath = "/opt/xbrother/xboard/config/tlp_config_ui.json";
  } else {
    alpPath = "/xbrother/app/xboard.v2/config/alp_config_ui.json";
    tlpPath = "/xbrother/app/xboard.v2/config/tlp_config_ui.json";
  }

  if (access(alpPath.c_str(), F_OK) != 0 ||
      access(tlpPath.c_str(), F_OK) != 0) {
    Error("can not find alp_config_ui.json or tlp_config_ui.json!");
    return FILE_FIND_ERROR;
  }
  std::ifstream alpFs(alpPath);
  std::ifstream tlpFs(tlpPath);
  nlohmann::json jsAlpUi;
  nlohmann::json jsTlpUi;
  try {
    alpFs >> jsAlpUi;
    tlpFs >> jsTlpUi;
    // parse jsAlpUi->jsAlp
    for (const auto& js : jsAlpUi) {
      nlohmann::json jsSchema;
      jsSchema["type"] = "object";
      jsSchema["title"] = js["title"];
      for (const auto& param : js["params"]) {
        if (param["value_type"] == "map") {
          std::string value = param["value"];
          std::string key = param["key"];
          std::unordered_map<std::string, std::string> paramResult;
          util::SplitStringToMap(value, ":", ",", paramResult);
          for (const auto& res : paramResult) {
            jsSchema["properties"][key]["enum"].push_back(res.first);
            jsSchema["properties"][key]["enumNames"].push_back(res.second);
          }
        } else {
          std::string key = param["key"];
          jsSchema["properties"][key]["pattern"] = param["validate"];
          jsSchema["properties"][key]["type"] = param["value"].type_name();
          jsSchema["properties"][key]["title"] = param["title"];
          jsSchema["properties"][key]["description"] = param["tip"];
          jsSchema["properties"][key]["default"] = param["value"];
          jsSchema["properties"][key]["pattern"] = param["validate_info"];
        }
      }
      std::string name = js["id"];
      jsAlp[name] = jsSchema;
    }
    // parse jsTlpUi->jsTlp

    nlohmann::json jsComConfig;
    std::string comConfigPath = "/opt/xbrother/xtemplates/config_sys_com.json";
    if (!isV3_) {
      comConfigPath = "/xbrother/app/xtemplate/config_sys_com.json";
      std::ifstream fsCom(comConfigPath);
      fsCom >> jsComConfig;
      jsComConfig = jsComConfig["data"];
    } else {
      std::ifstream fsCom(comConfigPath);
      fsCom >> jsComConfig;
    }

    for (const auto& js : jsTlpUi) {
      nlohmann::json jsSchema;
      jsSchema["type"] = "object";
      jsSchema["title"] = js["title"];
      for (const auto& param : js["params"]) {
        if (param["value_type"] == "map") {
          std::string value = param["value"];
          std::string key = param["key"];
          if (!value.empty()) {
            std::unordered_map<std::string, std::string> paramResult;
            util::SplitStringToMap(value, ":", ",", paramResult);

            for (const auto& res : paramResult) {
              jsSchema["properties"][key]["enum"].push_back(res.first);
              jsSchema["properties"][key]["enumNames"].push_back(res.second);
            }
          }
          if (key == "com") {
            for (nlohmann::json::iterator it = jsComConfig.begin();
                 it != jsComConfig.end(); it++) {
              jsSchema["properties"][key]["enum"].push_back(it.key());
              jsSchema["properties"][key]["enumNames"].push_back(it.value());
            }
          }

        } else {
          std::string key = param["key"];
          jsSchema["properties"][key]["pattern"] = param["validate"];
          jsSchema["properties"][key]["type"] = param["value"].type_name();
          jsSchema["properties"][key]["title"] = param["title"];
          jsSchema["properties"][key]["description"] = param["tip"];
          jsSchema["properties"][key]["default"] = param["value"];
          jsSchema["properties"][key]["pattern"] = param["validate_info"];
        }
      }
      std::string name = js["id"];
      jsTlp[name] = jsSchema;
    }
  } catch (const std::exception& e) {
    Error("err when init alp/tlp,err:{}", e.what());
    return FILE_PARSE_ERROR;
  }

  return SUCCESS_X;
}

IApp* CreateApp() { return CollectApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
