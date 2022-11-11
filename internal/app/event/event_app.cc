#include "internal/app/event/event_app.h"

#include <nlohmann/json.hpp>
#include <sstream>

#include "configs/config_json.h"
#include "internal/app/event/change_event_plugin.h"
#include "internal/app/event/compress_process.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/fliter_process.h"
#include "internal/app/event/lose_event_plugin.h"
#include "internal/app/event/output_db.h"
#include "internal/app/event/output_mq.h"
#include "internal/app/event/processor_factory.h"
#include "internal/app/event/soe_event_plugin.h"
#include "internal/app/event/status_event_plugin.h"
#include "internal/app/event/threshold_event_plugin.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
using internal::pkg::proto::common::PushValueReq;

namespace xbrother {
namespace xboard {

EventApp* EventApp::g_pEventApp = new EventApp;

EventApp* EventApp::GetInstance() { return g_pEventApp; }

std::string EventApp::GetName() { return "event"; }

std::string EventApp::GetVersion() { return "0.0.1"; }

IApp* CreateApp() { return EventApp::GetInstance(); }

int EventApp::Init(IAppContext* context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //获取EventApp配置
  AppManager* appmgr = dynamic_cast<AppManager*>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf* appConf = appmgr->GetAppConfByName("event");
  if (!appConf) {
    Error("GetAppConfByName event return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<EventConf>(appConf->conf,
                                                          event_json, m_cfg);

  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  m_processApp = dynamic_cast<IBroker*>(app.get());
  if (m_processApp == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //订阅上游处理器的测点队列
  QueueConf conf = m_cfg->subscribe.valueQueue;
  conf.queue = conf.queue;
  ret = m_processApp->Subscribe(&conf, m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", conf.queue, getErrMsg(ret));
    return APP_START_ERROR;
  }

  //订阅上游处理器的事件
  // QueueConf confevent = m_cfg->subscribe.eventQueue;
  // confevent.queue = conf.queue;
  // int ret = m_processApp->Subscribe(&confevent, m_eventQueue);
  // if (ret != SUCCESS_X) {
  //  Error("Subscribe queue:{} failed:{}", confevent.queue, getErrMsg(ret));
  //  return APP_START_ERROR;
  //}

  //初始化数据库输出器
  if (SUCCESS_X != (ret = OutputDB::GetInstance()->Connect(context))) {
    Error("OutputDB Connect failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("OutputDB Connect success");

  //初始化数据库输出器
  if (SUCCESS_X != (ret = OutputMQ::GetInstance()->Connect(context))) {
    Error("OutputMQ Connect failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("OutputMQ Connect success");

  //处理器顺序
  if (!m_cfg->order.first.empty()) m_procOrder[m_cfg->order.first] = 0;
  if (!m_cfg->order.second.empty()) m_procOrder[m_cfg->order.second] = 1;
  if (!m_cfg->order.third.empty()) m_procOrder[m_cfg->order.third] = 2;

  //解析规则
  OpenRuleFile(m_cfg->rule.rule_path);

  //创建处理链
  CreateProcessChain();

  m_spotMgr = std::make_shared<SoptManager>();
  m_spotMgr->Init();

  //创建定时器管理器
  m_timerMgr = std::make_shared<CTimerManager>();
  // OutputDB::GetInstance()->Write({});

  Info("Init EventApp Success");
  return SUCCESS_X;
}

int EventApp::Start() {
  if (!m_started) {
    m_started = true;
    std::thread timer_tm(&EventApp::TimerLoop, this);
    pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
    std::thread recv_tm(
        /*&EventApp::RecvSpotValue*/ &EventApp::TestRecvSpotValue, this);
    pthread_setname_np(recv_tm.native_handle(), "RecvSpotValue");
    // std::thread recv_event(&EventApp::RecvEvent, this);
    // pthread_setname_np(recv_event.native_handle(), "RecvEvent");
    m_timerThread.swap(timer_tm);
    m_recvSpotThread.swap(recv_tm);
    // m_recvEventThread.swap(recv_event);

    m_timerMgr->AddTimer(20000, CheckEvent, nullptr);
    Info("Start EventApp Success");
  }
  return SUCCESS_X;
}

int EventApp::Stop() {
  if (m_started) {
    m_started = false;
    m_timerThread.join();
    m_recvSpotThread.join();
    m_recvEventThread.join();
    Info("event app stopped success");
  }
  return SUCCESS_X;
}

int EventApp::OpenRuleFile(const std::string& path) {
  if (path.empty()) return -1;
  std::string strPath = path + "/alarm.tar";
  std::string strCmd =
      std::string("tar -xvf ") + strPath + std::string(" -C ") + path;
  system(strCmd.c_str());
  std::cout << "strCmd:" << strCmd << std::endl;
  std::string strRuleMap = path + "/ruleMap.json";
  ParseRuleMapFile(strRuleMap);

  return SUCCESS_X;
}

int EventApp::OpencompressFile(const std::string& path) {
  if (path.empty()) return -1;
  std::string strPath = path + "/compress.tar";
  std::string strCmd =
      std::string("tar -xvf ") + strPath + std::string(" -C ") + path;
  system(strCmd.c_str());
  std::cout << "strCmd:" << strCmd << std::endl;
  std::string strCompress = path + "/compressMap.json";
  m_mapRuleMap.clear();
  ParseCompressFile(strCompress);
  return SUCCESS_X;
}

int EventApp::ParseRuleMapFile(const std::string& fileName) {
  if (fileName.empty()) return -1;

  nlohmann::json jsRuleMap;

  std::ifstream file(fileName);
  if (!file.is_open()) {
    Error("open plan file error");
    return -1;
  }

  try {
    file >> jsRuleMap;
    if (jsRuleMap.is_discarded()) {
      Error("parse json error");
      return -1;
    }
    auto rulreMap = jsRuleMap["ruleMap"];
    std::vector<JSRule> vecRule;
    for (auto& ruleMapItem : rulreMap) {
      string relid = ruleMapItem["reid"].get<string>();
      auto ruleItems = ruleMapItem["rule"];
      for (auto& ruleItem : ruleItems) {
        JSRule rule;
        rule.name = ruleItem["name"].get<std::string>();
        rule.type = ruleItem["type"].get<std::string>();
        rule.payload = ruleItem["payload"].get<std::string>();
        rule.displayName = ruleItem["display_name"].get<std::string>();
        rule.description = ruleItem["description"].get<std::string>();
        auto timeItem = ruleItem["update_time"];
        if (!timeItem.empty())
          rule.updateTime = timeItem["seconds"].get<int64_t>();
        timeItem = ruleItem["create_time"];
        if (!timeItem.empty())
          rule.createTime = timeItem["seconds"].get<int64_t>();
        timeItem = ruleItem["delete_time"];
        if (!timeItem.empty())
          rule.deleteTime = timeItem["seconds"].get<int64_t>();
        vecRule.emplace_back(rule);
      }
      m_mapRuleMap[relid] = vecRule;
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return -1;
  }

  return SUCCESS_X;
}

int EventApp::ParseGroupFile(const std::string& fileName) {
  /*if (fileName.empty()) return -1;

  nlohmann::json jsGroup;
  // std::vector<Group> vecGroup;

  std::ifstream file(fileName);
  if (!file.is_open()) {
    Error("open plan file error");
    return -1;
  }

  try {
    file >> jsGroup;
    if (jsGroup.is_discarded()) {
      Error("parse json error");
      return -1;
    }

    for (const auto& groupItem : jsGroup) {
      if (!groupItem.contains("parent") || !groupItem.contains("name"))
        continue;
      JSGroup group;
      group.parent = groupItem["parent"].get<std::string>();
      group.name = groupItem["name"].get<std::string>();
      group.display_name = groupItem["display_name"].get<std::string>();
      group.description = groupItem["description"].get<std::string>();
      for (const auto& ruleItem : groupItem["rules"]) {
        if (!ruleItem.contains("payload")) continue;
        JSRule rule;
        rule.name = ruleItem["name"].get<std::string>();
        rule.type = ruleItem["type"].get<std::string>();
        rule.payload = ruleItem["payload"].get<std::string>();
        rule.display_name = ruleItem["display_name"].get<std::string>();
        rule.description = ruleItem["description"].get<std::string>();
        auto timeItem = ruleItem["update_time"];
        if (!timeItem.empty())
          rule.update_time = timeItem["seconds"].get<int64_t>();
        timeItem = ruleItem["create_time"];
        if (!timeItem.empty())
          rule.create_time = timeItem["seconds"].get<int64_t>();
        timeItem = ruleItem["delete_time"];
        if (!timeItem.empty())
          rule.delete_time = timeItem["seconds"].get<int64_t>();
        group.rules.emplace_back(rule);
      }
      //压缩规则
      if (groupItem.contains("compressor")) {
        auto compItem = groupItem["compressor"];
        group.compressor.enable = true;
        nlohmann::json comPayload;
        comPayload["mode"] = compItem["mode"].get<std::string>();
        comPayload["value"] = compItem["value"].get<float>();
        comPayload["interval"] = compItem["interval"].get<int>();
        group.compressor.payload = comPayload.dump();
      } else {
        group.compressor.enable = false;
      }
      m_vecGoups.emplace_back(group);
    }
  } catch (const std::exception& e) {
    Error("parse plan rule error:{}", e.what());
    return -1;
  }*/

  return SUCCESS_X;
}

int EventApp::ParseCompressFile(const std::string& fileName) {
  if (fileName.empty()) return -1;

  nlohmann::json jsRuleMap;

  std::ifstream file(fileName);
  if (!file.is_open()) {
    Error("open plan file error");
    return -1;
  }

  try {
    file >> jsRuleMap;
    if (jsRuleMap.is_discarded()) {
      Error("parse json error");
      return -1;
    }
    auto rulreMap = jsRuleMap["ruleMap"];
    for (auto& ruleMapItem : rulreMap) {
      string relid = ruleMapItem["reid"].get<string>();
      auto ruleItem = ruleMapItem["rule"];
      JSCompressor rule;
      nlohmann::json comPayload;
      comPayload["mode"] = ruleItem["mode"].get<std::string>();
      comPayload["value"] = ruleItem["value"].get<float>();
      comPayload["interval"] = ruleItem["interval"].get<int>();
      rule.payload = comPayload.dump();

      m_mapComMap[relid] = rule;
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return -1;
  }

  return SUCCESS_X;
}

int EventApp::CreateProcessChain() {
  std::shared_lock<std::shared_mutex> lock(m_mutexRule);
  m_procChain.clear();
  m_setOldRules = m_setNewRules;
  for (const auto& ruleMap : m_mapRuleMap) {
    std::string reID = ruleMap.first;
    /****test******/
    reID = "0_57_1_1_0";
    /****test******/
    std::vector<std::vector<IProcessor*>> vecProcChain;

    std::vector<IProcessor*> procChin;
    IProcessor* fileProc = nullptr;
    IProcessor* eventProc = nullptr;
    for (int i = 0; i < int(m_procOrder.size()); i++)
      procChin.emplace_back(nullptr);

    auto rules = ruleMap.second;
    //添加过滤和事件生成器
    for (const auto& rule : rules) {
      m_setNewRules.insert(rule.name);
      if (rule.type == "ValidateRule") {  //过滤器
        fileProc = ProcessorFactory<FilterProcess>::CreateProcess();
        fileProc->Unmarshal(rule.payload);
        procChin[m_procOrder["filter"]] = fileProc;
      } else if (rule.type == "ThresholdRule") {  //阈值算法
        eventProc = ProcessorFactory<ThresholdEventPlugin>::CreateProcess();
        eventProc->Unmarshal(rule.payload);
        procChin[m_procOrder["event"]] = eventProc;
      } else if (rule.type == "ChangeRule") {  //变化算法
        eventProc = ProcessorFactory<ChangeEventPlugin>::CreateProcess();
        eventProc->Unmarshal(rule.payload);
        procChin[m_procOrder["event"]] = eventProc;
      }
    }
    vecProcChain.emplace_back(procChin);
    m_procChain[reID] = vecProcChain;
  }
  return SUCCESS_X;
}

int EventApp::UpdateProcessChain() {
  for (const auto& comMap : m_mapComMap) {
    auto reID = comMap.first;
    auto comRule = comMap.second;
    for (auto& vecProcs : m_procChain) {
      if (reID == vecProcs.first) {
        for (auto& procs : vecProcs.second) {
          IProcessor* compressProc = nullptr;
          compressProc = ProcessorFactory<CompressProcess>::CreateProcess();
          compressProc->Unmarshal(comRule.payload);
          procs[m_procOrder["compress"]] = compressProc;
        }
      }
    }
  }
  return SUCCESS_X;
}

int EventApp::TimerLoop() {
  while (m_started) {
    m_timerMgr->DetectTimerList();
    usleep(1000);
  }
  return SUCCESS_X;
}

int EventApp::RecvSpotValue() {
  bool hasValue = false;
#ifdef PUSHDIRECT
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  int size = 0;
  std::string data;
  SpotValue boardInfo;
  std::vector<SpotValue> spotValues;
  PushValueReq request;
#endif

  while (m_started) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
#else
    hasValue = m_valueQueue->Pop(data);
#endif

    if (hasValue) {
#ifndef PUSHDIRECT
      //解包队列数据，如果失败丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }

      //转成内部结构
      SpotValue_Proto2Agent(request.board(), &boardInfo);
      size = request.spots_size();
      spotValues.resize(size);
      for (int i = 0; i < size; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
      }
#endif

#ifdef PUSHDIRECT
      //测点根据规则处理
      ProcessSpotValue(wrapper->spotvalues);
#else
      //测点根据规则处理
      ProcessSpotValue(spotValues);
#endif
    }

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_processApp->UnSubscribe(m_valueQueue);

  return SUCCESS_X;
}

int EventApp::TestRecvSpotValue() {
  SpotValueWrapper wrapper;

  SpotValue spot;
  spot.resource_id = "0_57_1_1_0";
  spot.value = "60";
  spot.status = XbrotherStatus::Normal;
  std::vector<SpotValue> vecSpot;
  vecSpot.push_back(spot);
  wrapper.spotvalues = std::make_shared<std::vector<SpotValue>>(vecSpot);
  wrapper.spotvalues->push_back(spot);
  wrapper.boardinfo = nullptr;
  std::shared_ptr<SpotValueWrapper> spotPtr =
      std::make_shared<SpotValueWrapper>(wrapper);
  while (m_started) {
    if (++m_count % 30 == 0) {
      spotPtr->spotvalues->at(0).value = "110";
      // spotPtr->spotvalues->at(0).status = XbrotherStatus::CommunicationError;
    } else {
      // spotPtr->spotvalues->at(0).status = XbrotherStatus::Normal;
      spotPtr->spotvalues->at(0).value = "60";
    }
    ProcessSpotValue(spotPtr->spotvalues);
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }
  return 0;
}

int EventApp::RecvEvent() {
  bool hasValue = false;
  std::shared_ptr<EventInfo> eventPtr;
  while (m_started) {
    // hasValue = m_eventQueue->PopEvent(eventPtr);
    if (hasValue) {
      std::cout << "recv a event:" << eventPtr->guid << std::endl;
    }
    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_processApp->UnSubscribe(m_eventQueue);
  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> values) {
  for (int i = 0; i < int(values->size()); i++) {
    std::cout << "RecvSpotValue ID:" << values->at(i).resource_id << std::endl;
    std::cout << "RecvSpotValue Value:" << values->at(i).value << std::endl;
    auto reID = values->at(i).resource_id;
    auto it = m_procChain.find(reID);
    if (it != m_procChain.end()) {
      auto vecProcChain = it->second;
      for (const auto& procChain : vecProcChain) {
        //顺序fiter->compress->event
        for (const auto& proc : procChain) {
          if (proc == nullptr) continue;
          if (proc->Process(values->at(i)) == RETURN_PASS) break;
        }
      }
    }
    // SOE和丢失事件
    auto itOther = m_procOther.find(reID);
    std::vector<IProcessor*> vecPrcOther{};
    if (itOther == m_procOther.end()) {
      IProcessor* procSOE = ProcessorFactory<SOEEventPlugin>::CreateProcess();
      IProcessor* procLose = ProcessorFactory<LostEventPlugin>::CreateProcess();
      vecPrcOther.emplace_back(procSOE);
      vecPrcOther.emplace_back(procLose);
      m_procOther[reID] = vecPrcOther;
    } else {
      vecPrcOther = itOther->second;
    }
    for (const auto& procOther : vecPrcOther) {
      procOther->Process(values->at(i));
    }
  }
  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(vector<SpotValue> values) {
  for (int i = 0; i < int(values.size()); i++) {
    auto it = m_procChain.find(values[i].resource_id);
    if (it != m_procChain.end()) {
      auto vecProcChain = it->second;
      for (const auto& procChain : vecProcChain) {
        //顺序fiter->compress->event
        for (const auto& proc : procChain) {
          if (proc == nullptr) continue;
          if (proc->Process(values[i]) == RETURN_PASS) break;
        }
      }
    }
  }
  return SUCCESS_X;
}

int EventApp::GetEventInfo(const EventInfoReq* request,
                           EventInfoResp* response) {
  //
  std::string selectLocal = request->select_local();
  double selectTime = request->select_time();
  int selectLevel = request->select_level();
  std::string selectType = request->select_type();
  int number = atoi(request->number().c_str());
  int size = atoi(request->size().c_str());

  auto TypeenumToString = [](Type type) -> std::string {
    if (type == Type::Abnormal) return "Abnormal";
    if (type == Type::Default) return "Default";
    if (type == Type::Error) return "Error";
    if (type == Type::Fault) return "Fault";
    if (type == Type::Lost) return "Lost";
    if (type == Type::Lower1) return "Lower";
    if (type == Type::Pause) return "Pause";
    if (type == Type::Upper) return "Upper";
    return "Default";
  };

  int index = 0;
  int total = 0;
  int startIndex = number * size;
  for (const auto& eventInfo : m_AllEvent) {
    /*if (!selectLocal.empty() &&
        selectLocal != eventInfo.second.resourceInfo.location)
      continue;
    if (selectTime > 0 &&
        selectTime != eventInfo.second.lifeCycle.at(0).timestamp)
      continue;
    if (selectLevel > 0 && selectLevel != eventInfo.second.level) continue;
    if (!selectType.empty() &&
        selectType != TypeenumToString(eventInfo.second.type))
      continue;*/
    if (startIndex > ++index) continue;
    if (++total >= size) break;
    auto eventDes = response->add_evnets();
    eventDes->set_event_id(eventInfo.second.guid);
    eventDes->set_event_content(eventInfo.second.lifeCycle.at(0).description);
    eventDes->set_monitor_object(eventInfo.second.resourceInfo.name);
    eventDes->set_create_time(eventInfo.second.lifeCycle.at(0).createtime);
    eventDes->set_recove_time(eventInfo.second.lifeCycle.at(0).recovetime);
    eventDes->set_event_type(TypeenumToString(eventInfo.second.type));
    eventDes->set_event_threshold(eventInfo.second.lifeCycle.at(0).threshold);
    eventDes->set_event_value(eventInfo.second.lifeCycle.at(0).snapshot);
    eventDes->set_confirm_status(
        std::to_string(eventInfo.second.lifeCycle.at(0).status));
    eventDes->set_confirm_person(eventInfo.second.lifeCycle.at(0).processor);
    eventDes->set_confirm_describe(
        eventInfo.second.lifeCycle.at(0).description);
    // break;
  }
  response->set_total(total);
  return SUCCESS_X;
}

int EventApp::PostUpdateRules(const FileReq* request, Empty* response) {
  //重新解析规则，创建处理链
  OpenRuleFile(m_cfg->rule.rule_path);

  //创建处理链
  CreateProcessChain();

  //已删除的规则产生的事件需要自动确认
  AutoConfirm();

  //更新数据库
  UpdateAutoConfirmToDB();

  return SUCCESS_X;
}

int EventApp::PostUpdateCompress(const FileReq* request, Empty* response) {
  OpencompressFile(m_cfg->rule.rule_path);
  std::shared_lock<std::shared_mutex> lock(m_mutexRule);
  UpdateProcessChain();
  return SUCCESS_X;
}

int EventApp::PostEventConfirm(const EventConfirmReq* request,
                               Empty* response) {
  std::string id = request->event_id();
  std::shared_lock<std::shared_mutex> lock(m_mutexRule);
  //修改DB
  EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(id);
  //修改缓存
  for (auto& event : m_AllEvent) {
    if (event.second.ruleId == id) {
      for (int i = 0; i < int(event.second.lifeCycle.size()); i++) {
        event.second.lifeCycle.at(i).status = Status::Confirm1;
      }
      for (int i = 0; i < int(event.second.roundCycle.size()); i++) {
        event.second.roundCycle.at(i).status = Status::Confirm1;
      }
    }
  }
  //修改缓存
  for (auto& event : m_nextSaveEvent) {
    if (event.second.ruleId == id) {
      for (int i = 0; i < int(event.second.lifeCycle.size()); i++) {
        event.second.lifeCycle.at(i).status = Status::Confirm1;
      }
      for (int i = 0; i < int(event.second.roundCycle.size()); i++) {
        event.second.roundCycle.at(i).status = Status::Confirm1;
      }
    }
  }

  return SUCCESS_X;
}

int EventApp::AutoConfirm() {
  std::shared_lock<std::shared_mutex> lock(m_mutexEvent);
  for (const auto& id : m_setNewRules) {
    if (m_setOldRules.find(id) == m_setOldRules.end()) {
      //修改DB
      EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(id);
      //修改缓存
      for (auto& event : m_AllEvent) {
        if (event.second.ruleId == id) {
          for (int i = 0; i < int(event.second.lifeCycle.size()); i++) {
            event.second.lifeCycle.at(i).status = Status::Confirm1;
          }
          for (int i = 0; i < int(event.second.roundCycle.size()); i++) {
            event.second.roundCycle.at(i).status = Status::Confirm1;
          }
        }
      }
      //修改修改缓存
      for (auto& event : m_nextSaveEvent) {
        if (event.second.ruleId == id) {
          for (int i = 0; i < int(event.second.lifeCycle.size()); i++) {
            event.second.lifeCycle.at(i).status = Status::Confirm1;
          }
          for (int i = 0; i < int(event.second.roundCycle.size()); i++) {
            event.second.roundCycle.at(i).status = Status::Confirm1;
          }
        }
      }
    }
  }
  return SUCCESS_X;
}

int EventApp::UpdateAutoConfirmToDB() {
  for (const auto& id : m_setNewRules) {
    if (m_setOldRules.find(id) == m_setOldRules.end()) {
      //修改DB
      EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(id);
    }
  }
  return SUCCESS_X;
}

int EventApp::GetDeviceInfo(const Empty* request, DeviceInfoResp* response) {
  auto dvIndo = EventApp::GetInstance()->GetSpotManager()->getDeviceInfo();
  response->set_device_info(dvIndo);
  return SUCCESS_X;
}

int EventApp::AddEvent(const EventInfo& eventInfo) {
  if (eventInfo.guid.empty()) return -1;
  std::shared_lock<std::shared_mutex> lock(m_mutexEvent);
  m_AllEvent[eventInfo.guid] = eventInfo;
  m_nextSaveEvent[eventInfo.guid] = eventInfo;
  OutputMQ::GetInstance()->Write(eventInfo);
  return SUCCESS_X;
}

int EventApp::DelEvent(const std::string& eventID) {
  std::shared_lock<std::shared_mutex> lock(m_mutexEvent);
  auto it = m_AllEvent.find(eventID);
  if (it != m_AllEvent.end()) {
    m_AllEvent.erase(it);
  }
  it = m_nextSaveEvent.find(eventID);
  if (it != m_nextSaveEvent.end()) {
    m_nextSaveEvent.erase(it);
  }
  return SUCCESS_X;
}
int EventApp::UpdateEvent(const std::string& eventID,
                          const EventInfo& eventInfo) {
  if (eventID.empty()) return -1;
  std::shared_lock<std::shared_mutex> lock(m_mutexEvent);
  m_AllEvent[eventInfo.guid] = eventInfo;
  m_nextSaveEvent[eventInfo.guid] = eventInfo;
  return SUCCESS_X;
}

void EventApp::CheckEvent(void* param) {
  OutputDB::GetInstance()->Write({});
  EventApp::GetInstance()->GetTimerMgr()->AddTimer(20000, CheckEvent, nullptr);
}
}  // namespace xboard
}  // namespace xbrother
