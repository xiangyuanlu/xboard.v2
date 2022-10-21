#include "internal/app/event/event_app.h"

#include "configs/config_json.h"
#include "internal/app/event/event_option_db_helper.h"
#include "internal/app/event/fliter_plugin.h"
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
                                                          event_json, cfg_);

  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  processApp_ = dynamic_cast<IBroker*>(app.get());
  if (processApp_ == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //订阅上游处理器的测点队列
  QueueConf conf = cfg_->subscribe.valueQueue;
  conf.queue = conf.queue;
  ret = processApp_->Subscribe(&conf, m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", conf.queue, getErrMsg(ret));
    return APP_START_ERROR;
  }

  //初始化数据库管理器
  if (SUCCESS_X !=
      (ret = EventOptionDBHelper::GetInstance()->Init(&cfg_->optionDB))) {
    Error("event db helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("event db helper init success");

  //解析规则
  // m_zipReader = std::make_shared<ZipReader>();
  OpenZipFile(cfg_->rule.rule_path);

  //创建处理链
  CreateProcessChain();

  //创建处理器管理器
  m_filterMgr = std::make_shared<FilterPluginManager>();
  m_filterMgr->Init();
  m_compressMgr = std::make_shared<CompressPluginManager>();
  m_compressMgr->Init();
  m_eventGenMgr = std::make_shared<EventGenPluginManager>();
  m_eventGenMgr->Init();

  m_spotMgr = std::make_shared<SoptManager>();
  m_spotMgr->Init();

  //创建定时器管理器
  m_timerMgr = std::make_shared<CTimerManager>();
  string a = "CheckEvent";
  m_timerMgr->AddTimer(1000 * 20, CheckEvent, (char*)a.c_str());
  Error("Init EventApp Success");
  std::cout << "Init EventApp Success" << std::endl;
  return SUCCESS_X;
}

int EventApp::Start() {
  if (!isStarted) {
    isStarted = true;
    std::thread timer_tm(&EventApp::TimerLoop, this);
    std::thread recv_tm(&EventApp::RecvSpotValue, this);
    timer_thread.swap(timer_tm);
    recv_value_thread.swap(recv_tm);
    std::cout << "Start EventApp Success" << std::endl;
  }
  return SUCCESS_X;
}

int EventApp::Stop() {
  if (isStarted) {
    isStarted = false;
    timer_thread.join();
    recv_value_thread.join();
    Info("event app stopped success");
    std::cout << "Stop EventApp Success" << std::endl;
  }
  return SUCCESS_X;
}

int EventApp::OpenZipFile(const std::string& path) {
  // if (!m_zipReader->opon(path)) {
  //   return PARAMS_ERROR;
  // }
  ParseRuleFile("ruleMap.json");
  ParseGroupFile("groups.json");
  ParsePlanFile("plans.json");

  return SUCCESS_X;
}

int EventApp::ParseRuleFile(const std::string& fileName) {
  /*unsigned char* buf = nullptr;
  unsigned long buf_size = 0;

  //读取文件
  if (!m_zipReader.FileExist(fileName)) {
    return false;
  }
  buf_size = m_zipReader.FileSize(filename);
  if (buf_size == 0) {
    return false;
  }

  buf_size += 2;
  buf = new unsigned char[buf_size];
  if (!m_zipReader.GetFileData(filename, buf, buf_size)) {
    delete[](buf);
    return PARAMS_ERROR;
  }

  // json to rule
  std::map<std::string, std::vector<std::string>> ruleMap;
  // for()
  delete[](buf);*/

  return SUCCESS_X;
}

int EventApp::ParseGroupFile(const std::string& fileName) {
  /*unsigned char* buf = nullptr;
  unsigned long buf_size = 0;

  //读取文件
  if (!m_zipReader.FileExist(fileName)) {
    return false;
  }
  buf_size = m_zipReader.FileSize(filename);
  if (buf_size == 0) {
    return false;
  }

  buf_size += 2;
  buf = new unsigned char[buf_size];
  if (!m_zipReader.GetFileData(filename, buf, buf_size)) {
    delete[](buf);
    return PARAMS_ERROR;
  }

  // json to rule
  std::map<std::string, std::vector<std::string>> ruleMap;
  // for()
  delete[](buf);*/
  return SUCCESS_X;
}

int EventApp::ParsePlanFile(const std::string& fileName) {
  /*unsigned char* buf = nullptr;
  unsigned long buf_size = 0;

  //读取文件
  if (!m_zipReader.FileExist(fileName)) {
    return false;
  }
  buf_size = m_zipReader.FileSize(filename);
  if (buf_size == 0) {
    return false;
  }

  buf_size += 2;
  buf = new unsigned char[buf_size];
  if (!m_zipReader.GetFileData(filename, buf, buf_size)) {
    delete[](buf);
    return PARAMS_ERROR;
  }

  // json to rule
  std::map<std::string, std::vector<std::string>> ruleMap;
  delete[](buf);*/
  return SUCCESS_X;
}

int EventApp::CreateProcessChain() {
  /***********test************/
  ProcessorRegister<IProcessor, FilterPlugin> fiter(FILTER);
  IProcessor* filter =
      ProcessorFactory<IProcessor>::Instance().GetProcessor(FILTER);
  std::vector<std::pair<Rules, IProcessor*>> vec;
  Rules rules;
  rules.filter.enable = true;
  // rules.filter.fliterType = "interval";
  rules.filter.fliterType = "times";
  rules.filter.id = 1;
  rules.filter.min = 100;
  rules.filter.max = 99999;
  rules.filter.type = "xxx";
  rules.filter.threshold = 5;
  vec.push_back(std::pair<Rules, IProcessor*>(rules, filter));
  m_prcChain["0_22_1_1_0"] = vec;
  /***********test************/

  /*for (const auto& ruleMap : m_rules) {
    auto rules = ruleMap.second;
    std::vector<std::pair<Rules, IProcessor*>> vec;
    for (const auto& rule : rules) {
      IProcessor* proc{nullptr};
      if (rule.filter.enable && rule.compress.enable) {
        ProcessorRegister<IProcessor, FilterAndCompress> targetProsses(
            FILTERANDCOMPRESS);
        proc = ProcessorFactory<IProcessor>::Instance().GetProcessor(
            FILTERANDCOMPRESS);
      } else if (rule.filter.enable) {
        ProcessorRegister<IProcessor, OnlyFilter> targetProsses(ONLYFILTER);
        proc =
            ProcessorFactory<IProcessor>::Instance().GetProcessor(ONLYFILTER);
      } else if (rule.compress.enable) {
        ProcessorRegister<IProcessor, Onlyompress> targetProsses(ONLYCOMPRESS);
        proc =
            ProcessorFactory<IProcessor>::Instance().GetProcessor(ONLYCOMPRESS);
      } else {
        ProcessorRegister<IProcessor, FilterAndCompress> targetProsses(
            EVENTGEN);
        proc = ProcessorFactory<IProcessor>::Instance().GetProcessor(EVENTGEN);
      }
      vec.push_back(std::pair<Rules, IProcessor*>(rule, proc));
    }
    m_prcChain[ruleMap.first] = vec;
  }*/
  return SUCCESS_X;
}

void EventApp::CheckEvent(void* param) {
  string a = "CheckEvent";
  EventApp::GetInstance()->GetTimerMgr()->AddTimer(
      10 * 1000, EventApp::CheckEvent, (char*)a.c_str());
  printf("---CheckEvent:%s-----\n", (char*)param);
  // std::cout << "----CheckEvent param:" << (char*)param << std::endl;
}

int EventApp::TimerLoop() {
  while (isStarted) {
    m_timerMgr->DetectTimerList();
    usleep(1000);
  }
  return SUCCESS_X;
}

int EventApp::RecvSpotValue() {
  int recvCount = 0;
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

  while (isStarted) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
#else
    hasValue = m_valueQueue->Pop(data);
#endif

    if (hasValue) {
      recvCount++;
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
  processApp_->UnSubscribe(m_valueQueue);

  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(std::shared_ptr<std::vector<SpotValue>> values) {
  for (int i = 0; i < int(values->size()); i++) {
    std::cout << "RecvSpotValue ID:" << values->at(i).resource_id << std::endl;
    std::cout << "RecvSpotValue Value:" << values->at(i).value << std::endl;
    auto it = m_prcChain.find(values->at(i).resource_id);
    if (it != m_prcChain.end()) {
      auto ruleAndProcs = it->second;
      for (auto proc : ruleAndProcs) {
        proc.second->Process(values->at(i), proc.first);
      }
    }
  }
  return SUCCESS_X;
}

int EventApp::ProcessSpotValue(vector<SpotValue> values) {
  for (int i = 0; i < int(values.size()); i++) {
    std::cout << "RecvSpotValue ID:" << values[i].resource_id << std::endl;
    std::cout << "RecvSpotValue Value:" << values[i].value << std::endl;
    auto it = m_prcChain.find(values[i].resource_id);
    if (it != m_prcChain.end()) {
      auto ruleAndProcs = it->second;
      for (auto proc : ruleAndProcs) {
        proc.second->Process(values[i], proc.first);
      }
    }
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
