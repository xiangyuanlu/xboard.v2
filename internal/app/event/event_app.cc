#include "internal/app/event/event_app.h"

#include <OpenXLSX.hpp>
#include <ctime>
#include <nlohmann/json.hpp>
#include <sstream>

#include "configs/config_json.h"
#include "internal/app/event/change_event_process.h"
#include "internal/app/event/compress_process.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/fliter_process.h"
#include "internal/app/event/lose_event_process.h"
#include "internal/app/event/output_db.h"
#include "internal/app/event/output_mq.h"
#include "internal/app/event/processor_factory.h"
#include "internal/app/event/soe_event_process.h"
#include "internal/app/event/status_event_process.h"
#include "internal/app/event/threshold_event_process.h"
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
  QueueConf confevent = m_cfg->subscribe.eventQueue;
  confevent.queue = conf.queue;
  ret = m_processApp->Subscribe(&confevent, m_eventQueue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", confevent.queue, getErrMsg(ret));
    return APP_START_ERROR;
  }

  Error("event config.json: dbName:{},rule path:{}", m_cfg->eventDB.name,
        m_cfg->rule.rule_path);

  //初始化数据库输出器
  m_dbOutput = make_shared<OutputDB>();
  m_dbOutput->Connect(context);

  Info("OutputDB Connect success");

  //初始化数据库输出器
  m_mqOutput = make_shared<OutputMQ>();
  m_mqOutput->Connect(context);
  Info("OutputMQ Connect success");

  //处理器顺序
  if (!m_cfg->order.first.empty()) m_procOrder[m_cfg->order.first] = 0;
  if (!m_cfg->order.second.empty()) m_procOrder[m_cfg->order.second] = 1;
  if (!m_cfg->order.third.empty()) m_procOrder[m_cfg->order.third] = 2;

  //解析规则
  AnalyseRuleFile(m_cfg->rule.rule_path);
  AnalyseCompressFile(m_cfg->rule.rule_path);

  //创建处理链
  CreateProcessChain();

  m_spotMgr = std::make_shared<SpotManager>();
  m_spotMgr->Init();

  //创建定时器管理器
  m_timerMgr = std::make_shared<CTimerManager>();

  InitAlarmLevel();
  InitAlarmType();
  InitConfirmStatus();
  Info("Init EventApp Success");
  return SUCCESS_X;
}

int EventApp::Start() {
  if (!m_started) {
    m_started = true;
    EventOptionDBHelper::GetInstance()->GetOptionDB()->BatchOperation();
    std::thread timer_tm(&EventApp::TimerLoop, this);
    pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
    std::thread recv_tm(&EventApp::RecvSpotValue, this);
    pthread_setname_np(recv_tm.native_handle(), "RecvSpotValue");
    // std::thread recv_event(&EventApp::RecvEvent, this);
    // pthread_setname_np(recv_event.native_handle(), "RecvEvent");
    m_timerThread.swap(timer_tm);
    m_recvSpotThread.swap(recv_tm);
    // m_recvEventThread.swap(recv_event);

    m_timerMgr->AddTimer(1 * 60 * 60 * 1000, CheckEvent, nullptr);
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

int EventApp::AnalyseRuleFile(const std::string& path) {
  if (path.empty()) return -1;
  std::string strPath = path + "/alarm.tar";
  std::string strCmd =
      std::string("tar -xvf ") + strPath + std::string(" -C ") + path;
  system(strCmd.c_str());
  std::string strRuleMap = path + "/ruleMap.json";
  ParseRuleMapFile(strRuleMap);

  return SUCCESS_X;
}

int EventApp::AnalyseCompressFile(const std::string& path) {
  if (path.empty()) return -1;
  std::string strPath = path + "/compress.tar";
  std::string strCmd =
      std::string("tar -xvf ") + strPath + std::string(" -C ") + path;
  system(strCmd.c_str());
  std::string strCompress = path + "/compressMap.json";
  m_mapComMap.clear();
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
    auto ruleMap = jsRuleMap["ruleMap"];
    std::vector<JSRule> vecRule;
    for (auto& ruleMapItem : ruleMap) {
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
      std::cout << "comprocess payload:" << rule.payload << std::endl;

      m_mapComMap[relid] = rule;
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return -1;
  }

  return SUCCESS_X;
}

int EventApp::CreateProcessChain() {
  std::lock_guard<std::mutex> lock(m_mutexRule);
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
        fileProc = ProcessorFactory::CreateProcess(ProcessType::FILTER);
        fileProc->Unmarshal(rule.payload);
        procChin[m_procOrder["filter"]] = fileProc;
      } else if (rule.type == "ThresholdRule") {  //阈值算法
        eventProc = ProcessorFactory::CreateProcess(ProcessType::THRESHOLD);
        eventProc->Unmarshal(rule.payload);
        procChin[m_procOrder["event"]] = eventProc;
      } else if (rule.type == "ChangeRule") {  //变化算法
        eventProc = ProcessorFactory::CreateProcess(ProcessType::CHANGE);
        eventProc->Unmarshal(rule.payload);
        procChin[m_procOrder["event"]] = eventProc;
      }
    }
    vecProcChain.emplace_back(procChin);
    m_procChain[reID] = vecProcChain;
  }
  UpdateCompressProcess();
  return SUCCESS_X;
}

int EventApp::UpdateCompressProcess() {
  for (const auto& comMap : m_mapComMap) {
    auto reID = comMap.first;
    auto comRule = comMap.second;
    for (auto& vecProcs : m_procChain) {
      if (reID == vecProcs.first) {
        for (auto& procs : vecProcs.second) {
          IProcessor* compressProc = nullptr;
          compressProc = ProcessorFactory::CreateProcess(ProcessType::COMPRESS);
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
  Error("TestRecvSpotValue success");
  SpotValueWrapper wrapper;
  SpotValue spot;
  spot.resource_id = "0_57_1_1_0";
  spot.value = "40";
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
    hasValue = m_eventQueue->PopEvent(eventPtr);
    if (hasValue) {
      // std::cout << "recv a event:" << eventPtr->guid << std::endl;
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
    auto reID = values->at(i).resource_id;
    /*************test*************/
    if (reID != "0_1_1_1_0") continue;
    /*************test*************/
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
    /****************test****************/
    else {
      for (const auto& ruleMap : m_mapRuleMap) {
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
            fileProc = ProcessorFactory::CreateProcess(ProcessType::FILTER);
            fileProc->Unmarshal(rule.payload);
            procChin[m_procOrder["filter"]] = fileProc;
          } else if (rule.type == "ThresholdRule") {  //阈值算法
            eventProc = ProcessorFactory::CreateProcess(ProcessType::THRESHOLD);
            eventProc->Unmarshal(rule.payload);
            procChin[m_procOrder["event"]] = eventProc;
          } else if (rule.type == "ChangeRule") {  //变化算法
            // eventProc = ProcessorFactory::CreateProcess(ProcessType::CHANGE);
            // eventProc->Unmarshal(rule.payload);
            // procChin[m_procOrder["event"]] = eventProc;
          }
        }
        if (!m_mapComMap.empty()) {
          IProcessor* compressProc =
              ProcessorFactory::CreateProcess(ProcessType::COMPRESS);
          compressProc->Unmarshal(
              "{\"interval\":60,\"mode\":\"ratio\",\"value\":50.0}");
          procChin[m_procOrder["compress"]] = compressProc;
        }

        vecProcChain.emplace_back(procChin);
        m_procChain[reID] = vecProcChain;
      }
    }
    /****************test****************/

    // SOE和丢失事件
    auto itOther = m_procOther.find(reID);
    std::vector<IProcessor*> vecPrcOther{};
    if (itOther == m_procOther.end()) {
      IProcessor* procSOE = ProcessorFactory::CreateProcess(ProcessType::SOE);
      IProcessor* procLose = ProcessorFactory::CreateProcess(ProcessType::LOSE);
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

bool EventApp::MatchEvent(const SelectCondition& condition,
                          const EventInfo& eventInfo) {
  auto selectLocal = condition.select_local();
  double startTime = condition.start_time();
  double endTime = condition.end_time();
  auto selectLevel = condition.select_level();
  auto selectType = condition.select_type();
  if (!selectLevel.empty()) {
    bool find{false};
    for (auto& level : selectLevel) {
      if (level == eventInfo.level) {
        find = true;
        break;
      }
    }
    if (!find) {
      return false;
    }
  }

  if (!selectType.empty()) {
    bool find{false};
    for (auto& type : selectType) {
      if (type == eventInfo.type) {
        find = true;
        break;
      }
    }
    if (!find) {
      return false;
    }
  }

  if (startTime != 0 && endTime != 0) {
    if (eventInfo.state.createtime < startTime ||
        eventInfo.state.createtime > endTime) {
      return false;
    }
  }

  if (!selectLocal.empty()) {
    bool find{false};
    for (auto& deId : selectLocal) {
      std::vector<std::string> vecSpot;
      GetSpotManager()->GetSpotByDevice(deId, vecSpot);
      for (auto reID : vecSpot) {
        if (reID == eventInfo.resourceId) {
          find = true;
          break;
        }
      }
    }
    if (!find) {
      return false;
    }
  }

  return true;
}

void EventApp::EventInfoToPB(const EventInfo& eventInfo, EventDesc* desc) {
  desc->set_event_id(eventInfo.guid);
  desc->set_event_level(m_mapAlarmLevel[eventInfo.level]);
  desc->set_event_content(eventInfo.description);
  desc->set_event_location(eventInfo.resourceInfo.location);
  desc->set_monitor_object(eventInfo.resourceInfo.name);
  desc->set_create_time(eventInfo.state.createtime);
  desc->set_recove_time(eventInfo.state.recovetime);
  desc->set_confirm_time(eventInfo.state.confrimtime);
  desc->set_event_type(m_mapAlarmType[eventInfo.type]);
  desc->set_event_threshold(eventInfo.state.threshold);
  desc->set_event_value(eventInfo.state.snapshot);
  desc->set_confirm_status(m_mapConfirmStatus[eventInfo.state.status]);
  desc->set_confirm_person(eventInfo.state.processor);
  desc->set_confirm_describe(eventInfo.state.description);
}

int EventApp::PostEventInfo(const EventInfoReq* request,
                            EventInfoResp* response) {
  int number = request->number();
  int size = request->size();
  int index = 0;
  int total = 0;
  int count = 0;
  int startIndex = (number - 1) * size;
  std::cout << "m_mapAllEvent size:" << m_mapAllEvent.size() << std::endl;
  for (const auto& eventInfo : m_mapAllEvent) {
    if (!MatchEvent(request->select_condition(), eventInfo.second)) continue;
    total++;
    if (startIndex > ++index) continue;
    if (++count > size) continue;
    auto eventDes = response->add_events();
    EventInfoToPB(eventInfo.second, eventDes);
  }
  response->set_total(total);
  return SUCCESS_X;
}

void EventApp::InitAlarmLevel() {
  m_mapAlarmLevel[Level::Emergency] = "紧急";
  m_mapAlarmLevel[Level::Critical] = "严重";
  m_mapAlarmLevel[Level::Major] = "重要";
  m_mapAlarmLevel[Level::Minor] = "次要";
  m_mapAlarmLevel[Level::Early] = "预警";
}

void EventApp::InitAlarmType() {
  m_mapAlarmType[Type::Lost] = "通讯中断";
  m_mapAlarmType[Type::Pause] = "停止采集";
  m_mapAlarmType[Type::Upper] = "过高报警";
  m_mapAlarmType[Type::Abnormal] = "不正常值";
  m_mapAlarmType[Type::Lower1] = "过低报警";
  m_mapAlarmType[Type::Error] = "错误数据";
  m_mapAlarmType[Type::Fault] = "故障";
  m_mapAlarmType[Type::Event1] = "事件";
  m_mapAlarmType[Type::Default] = "无条件不存储";
}
void EventApp::InitConfirmStatus() {
  m_mapConfirmStatus[Status::Born] = "产生";
  m_mapConfirmStatus[Status::Recover] = "恢复";
  m_mapConfirmStatus[Status::Accept] = "受理";
  m_mapConfirmStatus[Status::Confirm1] = "确认";
  m_mapConfirmStatus[Status::Masked] = "受理";
  m_mapConfirmStatus[Status::Cep] = "复杂收敛";
  m_mapConfirmStatus[Status::AssignedOrder] = "派单";
  m_mapConfirmStatus[Status::CancelOrder] = "撤销派单";
}

int EventApp::GetAlarmType(const Empty* request, AlarmTypeResp* response) {
  for (auto& type : m_mapAlarmType) {
    auto typeDate = response->add_type_list();
    typeDate->set_type_id(type.first);
    typeDate->set_type_name(type.second);
  }
  return SUCCESS_X;
}

int EventApp::GetAlarmLevel(const Empty* request, AlarmLevelResp* response) {
  for (auto& level : m_mapAlarmLevel) {
    auto levelDate = response->add_level_list();
    levelDate->set_level_id(level.first);
    levelDate->set_level_name(level.second);
  }
  return SUCCESS_X;
}

int EventApp::PostEventExport(const EventExportReq* request,
                              EventExportResp* response) {
  struct tm* tmp;
  char creatbuf[64], recoverbuf[64], comfrimbuf[64];
  auto size = request->id_list().size();
  int index = 1;
  OpenXLSX::XLDocument doc;
  string path = "/home/xbrother/event/";
  string evnetFile = "event.xlsx";
  if (access(path.c_str(), F_OK) == -1) {
    mkdir(path.c_str(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
  }
  doc.create(path + evnetFile);
  auto wks = doc.workbook().worksheet("Sheet1");
  //写表头
  wks.cell("A1").value() = "等级";
  wks.cell("B1").value() = "告警内容";
  wks.cell("C1").value() = "告警位置";
  wks.cell("D1").value() = "监控对象";
  wks.cell("E1").value() = "产生时间";
  wks.cell("F1").value() = "恢复时间";
  wks.cell("G1").value() = "告警类型";
  wks.cell("H1").value() = "告警阈值";
  wks.cell("I1").value() = "触发值";
  wks.cell("J1").value() = "确认状态";
  wks.cell("K1").value() = "确认人";
  wks.cell("L1").value() = "确认时间";
  wks.cell("M1").value() = "确认描述";

  auto AddRow = [&](const EventInfo& eventInfo) -> void {
    memset(creatbuf, 0, 64);
    memset(recoverbuf, 0, 64);
    memset(comfrimbuf, 0, 64);
    time_t ct(eventInfo.state.createtime);
    tmp = localtime(&ct);
    strftime(creatbuf, 64, "%Y-%m-%d %H:%M:%S", tmp);
    if (eventInfo.state.recovetime > 0) {
      time_t rt(eventInfo.state.recovetime);
      tmp = localtime(&rt);
      strftime(recoverbuf, 64, "%Y-%m-%d %H:%M:%S", tmp);
    } else {
      memcpy(recoverbuf, "未恢复", 64);
    }
    if (eventInfo.state.confrimtime > 0) {
      time_t ft(eventInfo.state.confrimtime);
      tmp = localtime(&ft);
      strftime(comfrimbuf, 64, "%Y-%m-%d %H:%M:%S", tmp);
    } else {
      memcpy(comfrimbuf, "未确认", 64);
    }

    std::string colSuffix = std::to_string(++index);
    wks.cell("A" + colSuffix).value() = m_mapAlarmLevel[eventInfo.level];
    wks.cell("B" + colSuffix).value() = eventInfo.state.description;
    wks.cell("C" + colSuffix).value() = eventInfo.resourceInfo.location;
    wks.cell("D" + colSuffix).value() = eventInfo.resourceInfo.name;
    wks.cell("E" + colSuffix).value() = creatbuf;
    wks.cell("F" + colSuffix).value() = recoverbuf;
    wks.cell("G" + colSuffix).value() = m_mapAlarmType[eventInfo.type];
    wks.cell("H" + colSuffix).value() = eventInfo.state.threshold;
    wks.cell("I" + colSuffix).value() = eventInfo.state.snapshot;
    wks.cell("J" + colSuffix).value() =
        m_mapConfirmStatus[eventInfo.state.status];
    wks.cell("K" + colSuffix).value() = eventInfo.state.processor;
    wks.cell("L" + colSuffix).value() = comfrimbuf;
    wks.cell("M" + colSuffix).value() = eventInfo.state.description;
  };

  if (size == 0) {  //全量导出
    for (auto& eventInfo : m_mapAllEvent) {
      if (!MatchEvent(request->select_condition(), eventInfo.second)) continue;
      AddRow(eventInfo.second);
    }
  } else {  //条件导出
    for (int i = 0; i < size; i++) {
      auto id = request->id_list().at(i);
      auto it = m_mapAllEvent.find(id);
      if (it != m_mapAllEvent.end()) {
        AddRow(it->second);
      }
    }
  }
  doc.save();
  response->set_file_name(path + evnetFile);
  return SUCCESS_X;
}

int EventApp::PostUpdateRules(const FileReq* request, Empty* response) {
  //重新解析规则，创建处理链
  AnalyseRuleFile(m_cfg->rule.rule_path);

  //创建处理链
  CreateProcessChain();

  //已删除的规则产生的事件需要自动确认
  AutoConfirm();

  //更新数据库
  UpdateAutoConfirmToDB();

  return SUCCESS_X;
}

int EventApp::PostUpdateCompress(const FileReq* request, Empty* response) {
  AnalyseCompressFile(m_cfg->rule.rule_path);
  std::lock_guard<std::mutex> lock(m_mutexRule);
  UpdateCompressProcess();
  return SUCCESS_X;
}

int EventApp::PostEventConfirm(const EventConfirmReq* request,
                               Empty* response) {
  std::string id = request->event_id();
  //修改DB
  EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(id);
  //修改缓存
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  for (auto& event : m_mapAllEvent) {
    if (event.second.ruleId == id) {
      event.second.state.status =
          Status(atoi(request->confirm_status().c_str()));
      event.second.state.description = request->confirm_des();
      event.second.state.confrimtime = time(nullptr);
      event.second.state.processor = request->confirm_preson();
    }
  }
  return SUCCESS_X;
}

int EventApp::AutoConfirm() {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  for (const auto& id : m_setNewRules) {
    if (m_setOldRules.find(id) == m_setOldRules.end()) {
      //修改DB
      EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(id);
      //修改缓存
      for (auto& event : m_mapAllEvent) {
        if (event.second.ruleId == id) {
          event.second.state.status = Status::Confirm1;
          event.second.state.description = "自动确认";
          event.second.state.confrimtime = time(nullptr);
          event.second.state.processor = "系统";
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
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_mapAllEvent[eventInfo.guid] = eventInfo;
  // m_mapSaveEvent[eventInfo.guid] = eventInfo;
  m_dbOutput->Write(eventInfo);
  // m_mqOutput->Write(eventInfo);
  return SUCCESS_X;
}

int EventApp::DelEvent(const std::string& eventID) {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  auto it = m_mapAllEvent.find(eventID);
  if (it != m_mapAllEvent.end()) {
    m_mapAllEvent.erase(it);
  }
  /*it = m_mapSaveEvent.find(eventID);
  if (it != m_mapSaveEvent.end()) {
    m_mapSaveEvent.erase(it);
  }*/
  return SUCCESS_X;
}
int EventApp::UpdateEvent(const std::string& eventID,
                          const EventInfo& eventInfo) {
  if (eventID.empty()) return -1;
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_mapAllEvent[eventInfo.guid] = eventInfo;
  // m_mapSaveEvent[eventInfo.guid] = eventInfo;
  return SUCCESS_X;
}

void EventApp::CheckEvent(void* param) {
  EventOptionDBHelper::GetInstance()->GetOptionDB()->BatchOperation();
  EventApp::GetInstance()->GetTimerMgr()->AddTimer(1 * 60 * 60 * 1000,
                                                   CheckEvent, nullptr);
}

void EventApp::ClearAllEvent() {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_mapAllEvent.clear();
}

void EventApp::ClearSaveEvent() {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_mapSaveEvent.clear();
}

void EventApp::SetEventStorage(int maxCount) {
  Info("set max event:{}", maxCount);
  EventOptionDBHelper::GetInstance()->GetOptionDB()->SetMaxStorage(maxCount);
}

}  // namespace xboard
}  // namespace xbrother
