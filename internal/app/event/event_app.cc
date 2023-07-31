#include "internal/app/event/event_app.h"

#include <malloc.h>

#include <OpenXLSX.hpp>
#include <ctime>
#include <sstream>

#include "configs/config_json.h"
#include "internal/app/event/assembly_info.h"
#include "internal/app/event/db/event_option_db_helper.h"
#include "internal/app/event/db/rule_option_db_helper.h"
#include "internal/app/event/output/output_db.h"
#include "internal/app/event/output/output_mq.h"
#include "internal/app/event/processors/change_event_process.h"
#include "internal/app/event/processors/compress_process.h"
#include "internal/app/event/processors/fliter_process.h"
#include "internal/app/event/processors/lose_event_process.h"
#include "internal/app/event/processors/processor_factory.h"
#include "internal/app/event/processors/soe_event_process.h"
#include "internal/app/event/processors/status_event_process.h"
#include "internal/app/event/processors/threshold_event_process.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/sys_util/x_instruction.h"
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
  xbrother::EnvVar::GetInstance()->CombineConf<EventConf>(appConf->conf, event_json, m_cfg);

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

  //获取collectApp
  auto collectApp = appmgr->GetAppByName("collect");
  if (collectApp == nullptr) {
    Error("GetAppByName collect failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  m_collectApp = dynamic_cast<CollectApp*>(collectApp.get());
  if (m_collectApp == nullptr) {
    Error("dynamic_cast collectApp failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //订阅上游处理器的测点队列
  QueueConf conf = m_cfg->subscribe.valueQueue;
  conf.queue = conf.queue;
  conf.topic = "preValue";
  ret = m_processApp->Subscribe(&conf, m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", conf.queue, getErrMsg(ret));
    return APP_START_ERROR;
  }

  //初始化数据库输出器
  m_dbOutput = make_shared<OutputDB>();
  ret = m_dbOutput->Connect(context);
  m_curEventNo = m_dbOutput->GetCount();
  if (m_curEventNo >= std::numeric_limits<int>::max()) {
    m_curEventNo = 0;
  }
  if (ret != SUCCESS_X) {
    Error("OutputDB Connect Failed");
  }

  //初始化数据库输出器
  m_mqOutput = make_shared<OutputMQ>();
  ret = m_mqOutput->Connect(context);
  if (ret != SUCCESS_X) {
    Error("OutputMQ Connect Failed");
  }

  // //初始化数据库管理器
  // if (SUCCESS_X != (ret = RuleOptionDBHelper::GetInstance()->Init(&m_cfg->eventDB))) {
  //   Error("event db helper init failed:{}", getErrMsg(ret));
  //   return ret;
  // }

  //处理器顺序
  if (!m_cfg->order.first.empty()) m_procOrder[m_cfg->order.first] = 0;
  if (!m_cfg->order.second.empty()) m_procOrder[m_cfg->order.second] = 1;
  if (!m_cfg->order.third.empty()) m_procOrder[m_cfg->order.third] = 2;

  //解析规则
  // AnalyseRuleFile(m_cfg->rule.rule_path);
  // AnalyseCompressFile(m_cfg->rule.rule_path);

  //创建处理链
  // GetAllRulesFromDB();
  // CreateProcessChain();

  m_spotMgr = std::make_shared<ResourceManager>();
  m_spotMgr->Init();

  //创建定时器管理器
  m_timerMgr = std::make_shared<CTimerManager>();

  m_addEventCache = std::make_shared<EventQueue>(m_cfg->eventCache.queueSize);
  m_recoveEventCache = std::make_shared<EventQueue>(m_cfg->eventCache.queueSize);

  EventConfigToMap();
  Info("Init EventApp Success");

  return SUCCESS_X;
}

int EventApp::Start() {
  if (!m_started) {
    m_started = true;
    std::thread timer_tm(&EventApp::TimerLoop, this);
    pthread_setname_np(timer_tm.native_handle(), "TimerLoop");
    std::thread recv_tm(&EventApp::RecvSpotValue, this);
    pthread_setname_np(recv_tm.native_handle(), "RecvSpotValue");
    std::thread write_tm(&EventApp::WriteDB, this);
    pthread_setname_np(write_tm.native_handle(), "WriteDB");
    std::thread update_tm(&EventApp::UpdateDB, this);
    pthread_setname_np(update_tm.native_handle(), "UpdateDB");
    m_timerThread.swap(timer_tm);
    m_recvSpotThread.swap(recv_tm);
    m_writeDBThread.swap(write_tm);
    m_updateDBThread.swap(update_tm);
    Info("Start EventApp Success");
  }
  return SUCCESS_X;
}

int EventApp::Stop() {
  if (m_started) {
    m_started = false;
    m_timerThread.join();
    m_recvSpotThread.join();
    m_writeDBThread.join();
    m_updateDBThread.join();
    Info("event app stopped success");
  }
  return SUCCESS_X;
}

int EventApp::AnalyseRuleFile(const std::string& path) {
  if (path.empty()) return TAR_FILE_ERROR;
  std::string strPath = path + "/alarm.tar";              //规则压缩包
  std::string strTmpRule = path + "/tmpalarm";            //临时解压文件夹
  std::string strRuleMap = strTmpRule + "/ruleMap.json";  //规则文件
  std::string strPlan = strTmpRule + "/rulePlans.json";   //规则文件
  std::string strGroups = strTmpRule + "/groups.json";    //规则文件
  xbrother::util::MakePath(strTmpRule);
  //解压到临时文件夹
  std::string strTar = std::string("tar -xvf ") + strPath + std::string(" -C ") + strTmpRule;

  //移除临时文件夹
  auto RemoveTmpRule = [&]() {
    std::string strRestore = "rm -rf " + strTmpRule;
    system(strRestore.c_str());
  };

  //解压
  system(strTar.c_str());

  if (!FileExist(strRuleMap)) {
    RemoveTmpRule();
    return TAR_FILE_ERROR;
  }

  //解析规则，如果失败则还原
  int ret = ParseRuleMapFile(strRuleMap);
  if (ret != SUCCESS_X) {
    RemoveTmpRule();
    return ret;
  }

  RemoveTmpRule();
  AddFilterRulesToDB();
  AddAlarmRulesToDB();
  return SUCCESS_X;
}

int EventApp::AnalyseCompressFile(const std::string& path) {
  if (path.empty()) return TAR_FILE_ERROR;
  std::string strPath = path + "/compress.tar";               //规则压缩包
  std::string strTmpRule = path + "/tmpcompress";             //临时解压文件夹
  std::string strRuleMap = strTmpRule + "/compressMap.json";  //规则文件
  std::string strPlan = strTmpRule + "/compressPlan.json";    //规则文件
  std::string strGroups = strTmpRule + "/compressors.json";   //规则文件
  xbrother::util::MakePath(strTmpRule);
  //解压到临时文件夹
  std::string strTar = std::string("tar -xvf ") + strPath + std::string(" -C ") + strTmpRule;

  //移除临时文件夹
  auto RemoveTmpRule = [&]() {
    std::string strRestore = "rm -rf " + strTmpRule;
    system(strRestore.c_str());
  };

  //解压
  system(strTar.c_str());

  if (!FileExist(strRuleMap)) {
    RemoveTmpRule();
    return TAR_FILE_ERROR;
  }

  //解析规则，如果失败则还原
  int ret = ParseCompressFile(strRuleMap);
  if (ret != SUCCESS_X) {
    RemoveTmpRule();
    return ret;
  }

  RemoveTmpRule();

  AddCompressRulesToDB();
  return SUCCESS_X;
}

int EventApp::ParseRuleMapFile(const std::string& fileName) {
  if (fileName.empty()) return RULE_PARSE_ERROR;

  nlohmann::json jsRuleMap;

  std::ifstream file(fileName);
  if (!file.is_open()) {
    Error("open plan file error");
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsRuleMap;
    if (jsRuleMap.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    m_mapFilerRule.clear();
    m_mapAlarmRule.clear();
    auto ruleMap = jsRuleMap["ruleMap"];
    std::vector<JSRule> vecFilerRule, vecAlarmRule;
    for (auto& ruleMapItem : ruleMap) {
      vecFilerRule.clear();
      vecAlarmRule.clear();
      string reId = ruleMapItem["reid"].get<string>();
      if (reId.empty()) continue;
      auto ruleItems = ruleMapItem["rule"];
      for (auto& ruleItem : ruleItems) {
        JSRule rule;
        RuleFormatConversion::Json2SingleObj(ruleItem, rule);
        if (rule.type == "ValidateRule") {
          vecFilerRule.push_back(rule);
        } else {
          vecAlarmRule.push_back(rule);
        }
      }
      if (!vecFilerRule.empty()) {
        m_mapFilerRule[reId] = vecFilerRule;
      }
      if (!vecAlarmRule.empty()) {
        m_mapAlarmRule[reId] = vecAlarmRule;
      }
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return RULE_PARSE_ERROR;
  }

  Info("Parse ruleMap File success");
  return SUCCESS_X;
}

int EventApp::ParseCompressFile(const std::string& fileName) {
  if (fileName.empty()) return RULE_PARSE_ERROR;

  nlohmann::json jsRuleMap;

  std::ifstream file(fileName);
  if (!file.is_open()) {
    Error("open plan file error");
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsRuleMap;
    if (jsRuleMap.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    m_mapCompressRule.clear();
    auto rulreMap = jsRuleMap["ruleMap"];

    vector<JSRule> vecComRule;
    for (auto& ruleMapItem : rulreMap) {
      vecComRule.clear();
      string reId = ruleMapItem["reid"].get<string>();
      if (reId.empty()) continue;
      auto ruleItems = ruleMapItem["rule"];
      for (auto& ruleItem : ruleItems) {
        JSRule rule;
        RuleFormatConversion::Json2SingleObj(ruleItem, rule);
        vecComRule.push_back(rule);
        break;  //一个测点只有一个压缩方案
      }
      if (!vecComRule.empty()) m_mapCompressRule[reId] = vecComRule;
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return RULE_PARSE_ERROR;
  }
  Info("Parse CompressMap File success");
  return SUCCESS_X;
}

int EventApp::CreateProcessChain() {
  ClearRule();
  // std::lock_guard<std::mutex> lock(m_mutexRule);
  m_setOldRules = m_setNewRules;
  m_setNewRules.clear();
  for (const auto& ruleMap : m_mapAlarmRule) {
    std::string reID = ruleMap.first;
    if (reID.empty()) continue;
    UpdateSigleProcessChain(reID);
  }
  //添加压缩器到处理链
  // UpdateCompressProcess();
  Info("Create process chain success");
  return SUCCESS_X;
}

int EventApp::UpdateCompressProcess() {
  for (const auto& comMap : m_mapCompressRule) {
    auto reID = comMap.first;
    auto comRule = comMap.second;
    if (reID.empty() || comRule.empty()) continue;
    auto it = m_procChain.find(reID);
    if (it == m_procChain.end()) continue;
    for (auto& procs : it->second) {
      std::shared_ptr<IProcessor> compressProc = nullptr;
      compressProc = ProcessorFactory::CreateProcess(ProcessType::COMPRESS);
      compressProc->Unmarshal(comRule.back().payload);
      procs[m_procOrder["compress"]] = compressProc;
    }
  }
  Info("Update CompressMap File success");
  return SUCCESS_X;
}

int EventApp::TimerLoop() {
  while (m_started) {
    m_timerMgr->DetectTimerList();
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }
  return SUCCESS_X;
}

int EventApp::RecvSpotValue() {
  Info("RecvSpotValue start");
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
      ProcessSpotValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      //测点根据规则处理
      ProcessSpotValue(boardInfo, spotValues);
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

int EventApp::WriteDB() {
  Info("event app WriteDB thread start success:{}", m_maxEvent);
  while (m_started) {
    auto queueSize = m_addEventCache->Size();
    if (queueSize > 0 && m_cfg->eventCache.sleepInterval > 0) {
      auto batchSize = std::min((int)queueSize, m_cfg->eventCache.batchSize);
      std::vector<EventInfo> events;
      EventInfo eventInfo;
      for (int i = 0; i < batchSize; i++) {
        m_addEventCache->Pop(eventInfo);
        events.push_back(eventInfo);
      }
      m_dbOutput->BatchWrite(events);

      std::this_thread::sleep_for(std::chrono::milliseconds(m_cfg->eventCache.sleepInterval));
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  return SUCCESS_X;
}

int EventApp::UpdateDB() {
  Info("event app UpdateDB thread start success:{}", m_maxEvent);
  while (m_started) {
    auto queueSize = m_recoveEventCache->Size();
    if (queueSize > 0 && m_cfg->eventCache.sleepInterval > 0) {
      auto batchSize = std::min((int)queueSize, m_cfg->eventCache.batchSize);
      std::vector<EventInfo> events;
      EventInfo eventInfo;
      for (int i = 0; i < batchSize; i++) {
        m_recoveEventCache->Pop(eventInfo);
        events.push_back(eventInfo);
      }
      m_dbOutput->BatchRecove(events);

      std::this_thread::sleep_for(std::chrono::milliseconds(m_cfg->eventCache.sleepInterval));
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(std::shared_ptr<SpotValue> boardinfo, std::shared_ptr<std::vector<SpotValue>> values) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  std::vector<SpotValue> validVaule;
  for (int i = 0; i < int(values->size()); i++) {
    bool pass = false;
    auto reID = values->at(i).resource_id;
    auto it = m_procChain.find(reID);
    if (it != m_procChain.end()) {
      auto vecProcChain = it->second;
      for (const auto& procChain : vecProcChain) {
        //顺序fiter->compress->event
        for (const auto& proc : procChain) {
          if (proc == nullptr) continue;
          if (proc->Process(values->at(i)) == RETURN_PASS) {
            pass = true;
            break;
          }
        }
      }
    }

    // SOE和丢失事件
    auto itOther = m_procOther.find(reID);
    std::vector<std::shared_ptr<IProcessor>> vecPrcOther{};
    if (itOther == m_procOther.end()) {
      // auto procSOE = ProcessorFactory::CreateProcess(ProcessType::SOE);
      auto procLose = ProcessorFactory::CreateProcess(ProcessType::LOSE);
      // vecPrcOther.emplace_back(procSOE);
      vecPrcOther.emplace_back(procLose);
      m_procOther[reID] = vecPrcOther;
    } else {
      vecPrcOther = itOther->second;
    }
    for (const auto& procOther : vecPrcOther) {
      procOther->Process(values->at(i));
    }
    //过滤了无效的测点值，把有效值推倒测点值队列
    if (!pass) validVaule.emplace_back(values->at(i));
  }

#ifdef PUSHDIRECT
  int ret = m_processApp->Publish(m_cfg->subscribe.valueQueue.topic, *(boardinfo.get()), validVaule);
  if (ret != SUCCESS_X) {
    Error("PublishValue failed:{}", getErrMsg(ret));
  }
#endif

  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(SpotValue boardinfo, vector<SpotValue> values) {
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

int EventApp::PostEventInfo(const EventInfoReq* request, EventInfoResp* response) {
  auto startTime = std::chrono::high_resolution_clock::now();
  EventOptionDBHelper::GetInstance()->GetOptionDB()->GetEvent(request, response);
  auto endTime = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
  // std::cout << "PostEventInfo take time:" << duration << "ms" << std::endl;
  Info("PostEventInfo take time:{}ms", duration);
  return SUCCESS_X;
}

int EventApp::PostAlarmRule(const AlarmRuleReq* request, AlarmRuleResp* response) {
  auto it = m_mapAlarmRule.find(request->re_id());
  if (it != m_mapAlarmRule.end()) {
    response->set_re_id(it->first);
    for (auto rule : it->second) {
      auto ruleDec = response->add_rules();
      ruleDec->set_type(rule.type);
      ruleDec->set_payload(rule.payload);
    }
    return SUCCESS_X;
  }
  return ID_NOT_FOUND_ERROR;
}

int EventApp::PostCompressRule(const AlarmRuleReq* request, AlarmRuleResp* response) {
  auto it = m_mapCompressRule.find(request->re_id());
  if (it != m_mapCompressRule.end()) {
    response->set_re_id(it->first);
    auto ruleDec = response->add_rules();
    ruleDec->set_type(it->second.at(0).type);
    ruleDec->set_payload(it->second.at(0).payload);
    return SUCCESS_X;
  }
  return ID_NOT_FOUND_ERROR;
}

void EventApp::EventConfigToMap() {
  for (const auto& type : m_cfg->alarmType) {
    m_mapAlarmType[type.id] = type.name;
  }
  for (const auto& level : m_cfg->alarmLevel) {
    m_mapAlarmLevel[level.id] = level.name;
  }
  for (const auto& status : m_cfg->confirmStatus) {
    m_mapConfirmStatus[status.id] = status.name;
  }
}

int EventApp::GetAlarmType(const Empty* request, AlarmTypeResp* response) {
  for (auto& type : m_mapAlarmType) {
    auto typeDate = response->add_type_list();
    typeDate->set_type_id(type.first + 1);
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

int EventApp::GetRuleSchema(const Empty* request, StringData* response) {
  nlohmann::json ruleSchema;

  string strPath = "/xbrother/rule/ruleSchema.json";
  if (!m_cfg->rule.rule_path.empty()) strPath = m_cfg->rule.rule_path;
  string strFile = strPath + "/" + "ruleSchema.json";

  std::ifstream tryOpen(strFile.c_str());
  if (!tryOpen.is_open()) {
    xbrother::util::MakePath(strPath);
    std::ofstream out(strFile.c_str());
    out << event_rule_schema;
    out.close();
  }
  response->set_data(strFile);

  return SUCCESS_X;
}

int EventApp::PostEventExport(const EventExportReq* request, EventExportResp* response) {
  return Event2Csv(request, response);
}

int EventApp::Event2Xlsx(const EventExportReq* request, EventExportResp* response) {
  auto startTime = std::chrono::high_resolution_clock::now();
  std::vector<EventInfo> vecInfo;
  uint32_t availableMem;
  xbrother::util::GetSysAvailableMem(availableMem);
  EventOptionDBHelper::GetInstance()->GetOptionDB()->ExportEvent(request, vecInfo);
  Info("Export event size:{}", vecInfo.size());
  auto endTime = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
  Info("PostEventExport take time:{}ms", duration);
  // std::cout << "Tmp event size:" << vecInfo.size() * sizeof(EventInfo) << std::endl;
  // std::cout << "event.xlsx size:" << vecInfo.size() * 3.5 << std::endl;

  Info("free memory:{}k", availableMem);
  auto eventCache = (vecInfo.size() * sizeof(EventInfo)) / 1024;  //单位kb
  if ((vecInfo.size() * 2.5 + eventCache) > 0.8 * availableMem) {
    return MEMORY_NOT_ENOUGH_ERROR;
  }

  auto startTime1 = std::chrono::high_resolution_clock::now();
  struct tm* tmp;
  char creatbuf[64], recoverbuf[64], comfrimbuf[64];
  int index = 1;
  OpenXLSX::XLDocument doc;
  string path = "/home/xbrother/tmpevent/";
  string evnetFile = "event.xlsx";
  xbrother::util::MakePath(path);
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
    wks.cell("B" + colSuffix).value() = eventInfo.description;
    wks.cell("C" + colSuffix).value() = eventInfo.resourceInfo.location;
    wks.cell("D" + colSuffix).value() = eventInfo.resourceInfo.name;
    wks.cell("E" + colSuffix).value() = creatbuf;
    wks.cell("F" + colSuffix).value() = recoverbuf;
    wks.cell("G" + colSuffix).value() = m_mapAlarmType[eventInfo.type];
    wks.cell("H" + colSuffix).value() = eventInfo.state.threshold;
    wks.cell("I" + colSuffix).value() = eventInfo.state.snapshot;
    wks.cell("J" + colSuffix).value() = m_mapConfirmStatus[eventInfo.state.status];
    wks.cell("K" + colSuffix).value() = eventInfo.state.processor;
    wks.cell("L" + colSuffix).value() = comfrimbuf;
    wks.cell("M" + colSuffix).value() = eventInfo.state.description;
  };

  int count = 0;
  for (auto& event : vecInfo) {
    AddRow(event);
    count++;
  }

  doc.save();
  response->set_file_name(path + evnetFile);
  auto endTime1 = std::chrono::high_resolution_clock::now();
  auto duration1 = std::chrono::duration_cast<std::chrono::milliseconds>(endTime1 - startTime1).count();
  Info("Event save to xlsx take time:{}ms", duration1);

  return SUCCESS_X;
}

int EventApp::Event2Csv(const EventExportReq* request, EventExportResp* response) {
  auto startTime = std::chrono::high_resolution_clock::now();
  std::vector<EventInfo> vecInfo;
  uint32_t availableMem;
  xbrother::util::GetSysAvailableMem(availableMem);
  EventOptionDBHelper::GetInstance()->GetOptionDB()->ExportEvent(request, vecInfo);
  if (vecInfo.empty()) {
    return SUCCESS_X;
  }
  Info("Export event size:{}", vecInfo.size());

  auto endTime = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
  Info("PostEventExport take time:{}ms", duration);

  Info("free memory:{}k", availableMem);
  auto eventCache = (vecInfo.size() * sizeof(EventInfo)) / 1024;  //单位kb
  if ((vecInfo.size() * 0.1 + eventCache) > 0.8 * availableMem) {
    return MEMORY_NOT_ENOUGH_ERROR;
  }

  auto startTime1 = std::chrono::high_resolution_clock::now();
  string path = "/home/xbrother/tmpevent/";
  string evnetFile = "event.csv";
  xbrother::util::MakePath(path);
  std::ofstream file(path + evnetFile);
  file << "等级,告警内容,告警位置,监控对象,产生时间,恢复时间,告警类型,告警阈值,触发值,确认状态,确认人,确认时间,确认描述"
       << std::endl;
  struct tm* tmp;
  char creatbuf[64], recoverbuf[64], comfrimbuf[64];
  for (auto& eventInfo : vecInfo) {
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

    file << m_mapAlarmLevel[eventInfo.level] << "," << eventInfo.description << "," << eventInfo.resourceInfo.location
         << "," << eventInfo.resourceInfo.name << "," << creatbuf << "," << recoverbuf << ","
         << m_mapAlarmType[eventInfo.type] << "," << eventInfo.state.threshold << "," << eventInfo.state.snapshot << ","
         << m_mapConfirmStatus[eventInfo.state.status] << "," << eventInfo.state.processor << "," << comfrimbuf << ","
         << eventInfo.state.description << std::endl;
  }
  file.close();

  auto endTime1 = std::chrono::high_resolution_clock::now();
  auto duration1 = std::chrono::duration_cast<std::chrono::milliseconds>(endTime1 - startTime1).count();
  Info("Save event to csv take time:{}ms", duration1);

  response->set_file_name(path + evnetFile);
  malloc_trim(0);
  return SUCCESS_X;
}

int EventApp::PostUpdateRules(const FileReq* request, Empty* response) {
  //重新解析规则，创建处理链
  int ret = AnalyseRuleFile(m_cfg->rule.rule_path);
  if (ret != SUCCESS_X) {
    return ret;
  }

  //创建处理链
  CreateProcessChain();

  //已删除的规则产生的事件需要自动确认
  AutoConfirm();

  return SUCCESS_X;
}

int EventApp::PostUpdateCompress(const FileReq* request, Empty* response) {
  int ret = AnalyseCompressFile(m_cfg->rule.rule_path);
  if (ret != SUCCESS_X) {
    return ret;
  }
  std::lock_guard<std::mutex> lock(m_mutexRule);
  UpdateCompressProcess();
  return SUCCESS_X;
}

int EventApp::PostEventConfirm(const EventConfirmReq* request, Empty* response) {
  std::string id = request->event_id();
  //修改DB
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  EventOptionDBHelper::GetInstance()->GetOptionDB()->EventConfirm(request);
  return SUCCESS_X;
}

int EventApp::AutoConfirm() {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  for (const auto& ruleSet : m_setNewRules) {
    auto it = m_setOldRules.find(ruleSet.first);
    if (it != m_setOldRules.end()) {
      auto newRuleIds = ruleSet.second;
      auto oldRuleIds = it->second;
      for (const auto& id : oldRuleIds) {
        if (newRuleIds.find(id) == newRuleIds.end()) {
          EventOptionDBHelper::GetInstance()->GetOptionDB()->AutoConfirm(id);
        }
      }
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
  if (eventInfo.guid.empty()) return PARAMS_ERROR;
  m_addEventCache->Push(eventInfo);
  m_mqOutput->Write(eventInfo);
  SetSpotStatus(eventInfo);
  m_curEventNo++;
  return SUCCESS_X;
}

int EventApp::DelEvent(const std::string& eventID) {
  if (eventID.empty()) return PARAMS_ERROR;
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_dbOutput->Remove(eventID);
  return SUCCESS_X;
}
int EventApp::UpdateEvent(const std::string& eventID, const EventInfo& eventInfo) {
  if (eventID.empty()) return PARAMS_ERROR;
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  m_dbOutput->Update(eventID, eventInfo);
  return SUCCESS_X;
}

int EventApp::RecoveEvent(const EventInfo& evetInfo) {
  if (evetInfo.guid.empty() || evetInfo.resourceId.empty()) return PARAMS_ERROR;
  // std::lock_guard<std::mutex> lock(m_mutexEvent);
  // m_dbOutput->Recover(evetInfo);
  m_recoveEventCache->Push(evetInfo);
  m_mqOutput->Write(evetInfo);
  RemoveSpotStatus(evetInfo.resourceId);
  return SUCCESS_X;
}

void EventApp::SetEventStorage(int maxEvent) {
  Info("set max event:{}", maxEvent);
  m_maxEvent = maxEvent;
  EventOptionDBHelper::GetInstance()->GetOptionDB()->SetMaxStorage(maxEvent);
}

int EventApp::SetSpotStatus(const EventInfo& eventInfo) {
  if (m_collectApp == nullptr) {
    return APP_START_ERROR;
  }
  //事件,确认，正常不需要显示状态
  if (eventInfo.type == Type::Event1 || eventInfo.type == Type::Confirm2 || eventInfo.type == Type::Normal1) {
    return SUCCESS_X;
  }

  XbrotherStatus type;
  type = XbrotherStatus(eventInfo.type);
  if (eventInfo.state.status == Status::Born) {
    m_collectApp->SetSpotStatus(eventInfo.resourceId, type);
  } else {
    m_collectApp->RemoveStatus(eventInfo.resourceId);
  }
  return SUCCESS_X;
}

int EventApp::RemoveSpotStatus(const std::string& reid) {
  if (!reid.empty()) m_collectApp->RemoveStatus(reid);
  return SUCCESS_X;
}

std::string EventApp::GetAlarmTypeName(Type alarmType) {
  auto it = m_mapAlarmType.find(alarmType);
  if (it != m_mapAlarmType.end()) {
    return it->second;
  }
  return "";
}

int EventApp::SetAlramRuleFormB(std::map<std::string, std::vector<JSRule>> alarmRules) {
  // m_mapAlarmRule = alarmRules;
  // CreateProcessChain();
  return SUCCESS_X;
}

int EventApp::AddAlarmRulesToDB() {
  for (const auto& ruleMap : m_mapAlarmRule) {
    std::string reID = ruleMap.first;
    auto rules = ruleMap.second;
    nlohmann::json js;
    //添加过滤和事件生成器
    js = RuleFormatConversion::MultipleObj2Json(rules);
    AddRule(reID, js.dump(), RULETYPE_ALARM);
  }
  return SUCCESS_X;
}

int EventApp::AddFilterRulesToDB() {
  for (const auto& ruleMap : m_mapFilerRule) {
    std::string reID = ruleMap.first;
    auto rules = ruleMap.second;
    nlohmann::json js;
    js = RuleFormatConversion::MultipleObj2Json(rules);
    AddRule(reID, js.dump(), RULETYPE_FILTER);
  }
  return SUCCESS_X;
}

int EventApp::AddCompressRulesToDB() {
  for (const auto& ruleMap : m_mapCompressRule) {
    std::string reID = ruleMap.first;
    if (reID.empty()) continue;
    auto rule = ruleMap.second;
    nlohmann::json js;
    js = RuleFormatConversion::MultipleObj2Json(rule);
    AddRule(reID, js.dump(), RULETYPE_COMPRESS);
  }

  return SUCCESS_X;
}

int EventApp::GetAllRulesFromDB() {
  std::map<std::string, SrtRule> allRule;
  RuleOptionDBHelper::GetInstance()->GetOptionDB()->GetAllRule(allRule);
  for (auto& rule : allRule) {
    auto reId = rule.first;
    JSRule jsRule;
    std::vector<JSRule> vecFilterRule, vecAlarmRule, vecCompressRule;
    // nlohmann::json json;
    if (!rule.second.strFilter.empty()) {
      RuleFormatConversion::Str2MultipleObj(rule.second.strFilter, vecFilterRule);
    }
    if (!rule.second.strAlarm.empty()) {
      RuleFormatConversion::Str2MultipleObj(rule.second.strAlarm, vecAlarmRule);
    }
    if (!rule.second.strCompress.empty()) {
      RuleFormatConversion::Str2MultipleObj(rule.second.strCompress, vecCompressRule);
    }
    if (!vecFilterRule.empty()) {
      m_mapFilerRule[reId] = vecFilterRule;
    }
    if (!vecAlarmRule.empty()) {
      m_mapAlarmRule[reId] = vecAlarmRule;
    }
    if (!vecCompressRule.empty()) {
      m_mapCompressRule[reId] = vecCompressRule;
    }
  }
  return SUCCESS_X;
}

int EventApp::GetRule(const string& reId, string& rule, const string& type) {
  return SUCCESS_X;
  // return RuleOptionDBHelper::GetInstance()->GetOptionDB()->GetRule(reId, rule, type);
}

int EventApp::UpdateRule(const string& reId, const string& rule, const string& type) {
  return SUCCESS_X;
  // return RuleOptionDBHelper::GetInstance()->GetOptionDB()->UpdateRule(reId, rule, type);
}
int EventApp::AddRule(const string& reId, const string& rule, const string& type) {
  UpdateSigleAlarmRule(reId, rule, type);
  return SUCCESS_X;
  // return RuleOptionDBHelper::GetInstance()->GetOptionDB()->AddRule(reId, rule, type);
}
int EventApp::DelRule(const string& reId, const string& type) {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  auto it = m_mapAlarmRule.find(reId);
  if (it != m_mapAlarmRule.end()) {
    m_mapAlarmRule.erase(it);
  }
  auto itProc = m_procChain.find(reId);
  if (itProc != m_procChain.end()) {
    for (auto& vecProc : itProc->second) {
      for (auto& proc : vecProc) {
        if (proc) proc->Stop();
      }
    }
    m_procChain.erase(itProc);
  }

  return SUCCESS_X;
  // return RuleOptionDBHelper::GetInstance()->GetOptionDB()->DelRule(reId, type);
}
int EventApp::ClearRule() {
  std::lock_guard<std::mutex> lock(m_mutexRule);
  for (auto& vecVecProc : m_procChain) {
    for (auto& vecProc : vecVecProc.second) {
      for (auto& proc : vecProc) {
        if (proc) proc->Stop();
      }
    }
  }
  m_mapAlarmRule.clear();
  m_procChain.clear();
  return SUCCESS_X;
}

void EventApp::UpdateSigleAlarmRule(const string& reId, const string& rule, const string& type) {
  std::vector<JSRule> vecCurRules;
  RuleFormatConversion::Str2MultipleObj(rule, vecCurRules);

  auto it = m_mapAlarmRule.find(reId);
  if (it == m_mapAlarmRule.end()) {
    m_mapAlarmRule[reId] = vecCurRules;
    UpdateSigleProcessChain(reId);
    return;
  }

  std::vector<JSRule> newVecRules = it->second;
  for (auto& curRule : vecCurRules) {
    bool found{false};
    for (auto& oldRule : newVecRules) {
      if (oldRule.id == curRule.id) {
        oldRule = curRule;
        found = true;
        break;
      }
    }
    if (!found) {
      newVecRules.push_back(curRule);
    }
  }
  m_mapAlarmRule[reId] = newVecRules;
  UpdateSigleProcessChain(reId);
}

void EventApp::UpdateSigleProcessChain(const string& reId) {
  if (reId.empty()) return;
  std::lock_guard<std::mutex> lock(m_mutexRule);
  auto itAlarmRule = m_mapAlarmRule.find(reId);
  if (itAlarmRule == m_mapAlarmRule.end()) return;
  std::vector<std::vector<std::shared_ptr<IProcessor>>> vecProcChain;
  std::vector<std::shared_ptr<IProcessor>> vecEventGen;
  std::set<std::string> ruleSet;
  std::shared_ptr<IProcessor> fileProc = nullptr;
  std::shared_ptr<IProcessor> eventProc = nullptr;
  auto rules = itAlarmRule->second;
  auto itFilter = m_mapFilerRule.find(reId);
  bool hasValidateRule = itFilter != m_mapFilerRule.end();

  //只有阈值算法和变化算法是真正的告警规则
  for (const auto& rule : rules) {
    ruleSet.insert(rule.name);
    if (rule.type == "ThresholdRule") {  //阈值算法
      eventProc = ProcessorFactory::CreateProcess(ProcessType::THRESHOLD);
      eventProc->Unmarshal(rule.payload);
      vecEventGen.emplace_back(eventProc);
    } else if (rule.type == "ChangeRule") {  //变化算法
      eventProc = ProcessorFactory::CreateProcess(ProcessType::CHANGE);
      eventProc->Unmarshal(rule.payload);
      vecEventGen.emplace_back(eventProc);
    }
  }
  //按照每个告警规则搭配过滤器和压缩器，压缩器在后续添加，此处只添加过滤器
  for (auto& eventGen : vecEventGen) {
    std::vector<std::shared_ptr<IProcessor>> procChin;
    for (int i = 0; i < int(m_procOrder.size()); i++) procChin.emplace_back(nullptr);
    if (hasValidateRule) {
      fileProc = ProcessorFactory::CreateProcess(ProcessType::FILTER);
      fileProc->Unmarshal(itFilter->second.back().payload);
    }
    procChin[m_procOrder["filter"]] = fileProc;
    procChin[m_procOrder["event"]] = eventGen;
    vecProcChain.emplace_back(procChin);
  }
  //如果只配置了过滤规则，需要搭配一个内置的告警
  if (hasValidateRule && vecEventGen.empty()) {
    std::vector<std::shared_ptr<IProcessor>> procChin;
    for (int i = 0; i < int(m_procOrder.size()); i++) procChin.emplace_back(nullptr);
    fileProc = ProcessorFactory::CreateProcess(ProcessType::FILTER);
    fileProc->Unmarshal(itFilter->second.back().payload);
    procChin[m_procOrder["filter"]] = fileProc;
    vecProcChain.emplace_back(procChin);
  }
  m_procChain[reId] = vecProcChain;
  m_setNewRules[reId] = ruleSet;

  //更新压缩器
  auto itCompressRule = m_mapCompressRule.find(reId);
  if (itCompressRule == m_mapCompressRule.end()) return;
  auto it = m_procChain.find(reId);
  if (it == m_procChain.end()) return;
  for (auto& procs : it->second) {
    std::shared_ptr<IProcessor> compressProc = nullptr;
    compressProc = ProcessorFactory::CreateProcess(ProcessType::COMPRESS);
    compressProc->Unmarshal(itCompressRule->second.back().payload);
    procs[m_procOrder["compress"]] = compressProc;
  }
}

int EventApp::AdvanceRPCSouth(const std::string& requestJsonStr, std::string& response) {
  nlohmann::json requestJson;
  requestJson = nlohmann::json::parse(requestJsonStr);
  if (!requestJson.contains("param")) return PARAMS_ERROR;
  if (!requestJson.contains("url")) return PARAMS_ERROR;
  if (!requestJson.contains("requestBody")) return PARAMS_ERROR;

  std::string param = requestJson["param"];
  std::string url = requestJson["url"];
  std::string requestBody = requestJson["requestBody"];

  if (param == "eventApp") {
    if (url == "rule") {
      DispatchRule(requestJsonStr, response);
    }
  } else {
    return m_collectApp->AdvanceRPCSouth(requestJsonStr, response);
  }
  return NOT_EXIST_ERROR;
}

int EventApp::AdvanceRPCNorth(const std::string& requestJson, std::string& response) { return 0; }

int EventApp::DispatchRule(const std::string& requestJsonStr, std::string& response) {
  nlohmann::json requestJson;
  requestJson = nlohmann::json::parse(requestJsonStr);
  if (!requestJson.contains("requestBody")) return PARAMS_ERROR;
  std::string ruleStr = requestJson["requestBody"];
  nlohmann::json ruleJson;
  requestJson = nlohmann::json::parse(ruleStr);
  std::string op, reId, type, rule;
  op = requestJson["op"];
  reId = requestJson["reId"];
  type = requestJson["type"];
  rule = requestJson["rule"];

  if (op == RULE_OP_ADD) {
    AddRule(reId, rule, type);
  } else if (op == RULE_OP_DEL) {
    DelRule(reId, type);
  } else if (op == RULE_OP_GET) {
    GetRule(reId, rule, type);
  } else if (op == RULE_OP_SET) {
    UpdateRule(reId, rule, type);
  } else if (op == RULE_OP_ClEAR) {
    ClearRule();
  } else if (op == RULE_BATCH_ADD) {
    BatchAddRule(rule);
  }
  return SUCCESS_X;
}

int EventApp::BatchAddRule(const std::string& ruleMap) {
  if (ruleMap.empty()) return RULE_PARSE_ERROR;
  nlohmann::json jsRuleMap;
  try {
    jsRuleMap = nlohmann::json::parse(ruleMap);
    if (jsRuleMap.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    m_mapAlarmRule.clear();
    std::vector<JSRule> vecAlarmRule;
    for (auto& ruleMapItem : jsRuleMap) {
      vecAlarmRule.clear();
      string reId = ruleMapItem["reid"].get<string>();
      if (reId.empty()) continue;
      auto ruleItems = ruleMapItem["rule"];
      for (auto& ruleItem : ruleItems) {
        JSRule rule;
        RuleFormatConversion::Json2SingleObj(ruleItem, rule);
        vecAlarmRule.push_back(rule);
      }
      if (!vecAlarmRule.empty()) {
        m_mapAlarmRule[reId] = vecAlarmRule;
      }
    }

    //创建处理器
    for (const auto& ruleMap : m_mapAlarmRule) {
      std::string reID = ruleMap.first;
      if (reID.empty()) continue;
      UpdateSigleProcessChain(reID);
    }

  } catch (const std::exception& e) {
    Error("parse plan json error:{}", e.what());
    return RULE_PARSE_ERROR;
  }

  Info("Parse ruleMap File success");
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother