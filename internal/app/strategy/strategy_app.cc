#include "internal/app/strategy/strategy_app.h"

#include "configs/config_json.h"
#include "internal/app/strategy/strategy_info_db_helper.h"
#include "internal/app/strategy/strategy_schedule_helper.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/queue/queue.h"
#include "pkg/boarddef/platform.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

using internal::pkg::proto::strategy::StrategyDesc;

namespace xbrother {
namespace xboard {

StrategyApp* StrategyApp::g_pStrategyApp = new StrategyApp;

StrategyApp::StrategyApp() : isStarted(false), lastFlushTime_(time(nullptr)) {}

StrategyApp::~StrategyApp() {}

StrategyApp* StrategyApp::GetInstance() { return g_pStrategyApp; }

int StrategyApp::Init(IAppContext* context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //根据环境配置组合生成strategy服务配置
  AppManager* appmgr = dynamic_cast<AppManager*>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf* appConf = appmgr->GetAppConfByName("strategy");
  if (!appConf) {
    Error("GetAppConfByName strategy return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<StrategyConf>(appConf->conf, strategy_json, cfg_);

  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  IBroker* processApp_ = dynamic_cast<IBroker*>(app.get());
  if (processApp_ == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //订阅上游处理器的测点及事件队列
  std::shared_ptr<IQueue> valueQueue;
  ret = processApp_->Subscribe(&cfg_->subscribe.valueQueue, valueQueue);
  if (ret != SUCCESS_X) {
    Error("Subscribe queue:{} failed:{}", cfg_->subscribe.valueQueue.queue, getErrMsg(ret));
    return ret;
  }
  // std::shared_ptr<IQueue> eventQueue;
  // ret = processApp_->Subscribe(&cfg_->subscribe.eventQueue, eventQueue);
  // if (ret != SUCCESS_X) {
  //	Error("Subscribe queue:{} failed:{}", cfg_->subscribe.eventQueue.queue, getErrMsg(ret));
  //	return ret;
  //}

  //获取上游的采集业务
  app = appmgr->GetAppByName("collect");
  if (app == nullptr) {
    Error("GetAppByName collect failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  ISouthPlatform* collectApp = dynamic_cast<ISouthPlatform*>(app.get());
  if (collectApp == nullptr) {
    Error("dynamic_cast ISouthPlatform failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  //初始化策略信息数据库管理器
  if (SUCCESS_X != (ret = StrategyInfoDBHelper::GetInstance()->Init(&cfg_->infoDB))) {
    Error("strategy info db helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("strategy info db helper init success");

  //初始化策略调度管理器
  if (SUCCESS_X != (ret = StrategyScheduleHelper::GetInstance()->Init(&cfg_->schedule))) {
    Error("strategy schedule helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("strategy schedule helper init success");

  //设置调度相关参数
  StrategyScheduleHelper::GetInstance()->GetScheduler()->SetDataTrigger(valueQueue);
  // StrategyScheduleHelper::GetInstance()->GetScheduler()->SetEventTrigger(eventQueue);
  StrategyScheduleHelper::GetInstance()->GetScheduler()->SetSleepInterval(cfg_->subscribe.sleepInterval);
  StrategyScheduleHelper::GetInstance()->GetScheduler()->SetSouthPlatform(collectApp);

  return SUCCESS_X;
}

int StrategyApp::Start() {
  int ret = 0;
  if (!isStarted) {
    //从数据库获取所有的策略记录
    std::vector<StrategyRecord> records;
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->GetAllStrategy(records);
    if (ret != SUCCESS_X) {
      Error("get all strategy failed:{}", getErrMsg(ret));
      return ret;
    }
    Info("get all strategy success, return {} records", records.size());

    //加载所有策略到调度器
    for (auto& record : records) {
      ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->UpdateStrategyRecord(&record);
      if (ret != SUCCESS_X) {
        Error("load strategy into scheduler failed:{}", getErrMsg(ret));
        return ret;
      }
      Info("load strategy name:{} to scheduler success", record.desc().name());
    }

    //启动策略调度
    ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->Start();
    if (ret != SUCCESS_X) {
      Error("strategy schedule start failed:{}", getErrMsg(ret));
      return ret;
    }

    //启动周期刷新数据库线程
    flushInfoDBThreadStatus_ = true;
    flushInfoDBThread_ = std::thread(&StrategyApp::flushInfoDBFunc, this);
    flushInfoDBThread_.detach();

    Info("strategy app started success");
    isStarted = true;
  }

  return SUCCESS_X;
}

int StrategyApp::Stop() {
  if (isStarted) {
    //释放周期刷新数据库线程
    flushInfoDBThreadStatus_ = false;

    //停止策略调度
    int ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->Stop();
    if (ret != SUCCESS_X) {
      Error("strategy schedule stop failed:{}", getErrMsg(ret));
      return ret;
    }

    Info("strategy app stopped success");
    isStarted = false;
  }

  return SUCCESS_X;
}

std::string StrategyApp::GetName() { return "strategy"; }

std::string StrategyApp::GetVersion() { return "0.0.1"; }

int StrategyApp::GetStrategyList(const GetStrategyListReq* request, GetStrategyListResp* response) {
  //数据库分页查询，获取策略信息列表
  // int ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->GetStrategyList(request, response);
  int ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->GetStrategyList(request, response);
  return ret;
}

int StrategyApp::GetStrategyContent(const StrategyName* request, StrategyContent* response) {
  //数据库单个查询，获取单个策略内容
  // int ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->GetStrategyContent(request, response);
  int ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->GetStrategyContent(request, response);
  return ret;
}

int StrategyApp::PostStrategyContent(const StrategyContent* request, Empty* response) {
  int ret = 0;
  std::string name = request->name();
  std::string last_name = request->last_name();

  //存在旧策略，则用旧策略覆盖，否则只变更新策略
  if (!last_name.empty() && last_name != name) {
    //获取旧策略的描述
    StrategyName old_name;
    old_name.set_name(last_name);
    StrategyDesc old_strategy_desc;
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->GetStrategyDesc(&old_name, &old_strategy_desc);
    if (ret != SUCCESS_X) {
      Error("get strategy desc from db name:{} failed:{}", last_name, getErrMsg(ret));
      return ret;
    }

    //新增或更新新策略的描述及内容
    StrategyRecord record;
    old_strategy_desc.set_name(name);
    record.mutable_desc()->CopyFrom(old_strategy_desc);
    record.mutable_content()->CopyFrom(*request);
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->UpdateStrategyRecord(&record);
    if (ret != SUCCESS_X) {
      Error("update strategy record to db name:{} failed:{}", name, getErrMsg(ret));
      return ret;
    }

    //删除旧策略
    StrategyNames names;
    names.add_names(last_name);
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->DelStrategy(&names);
    if (ret != SUCCESS_X) {
      Error("delete strategy to db name:{} failed:{}", last_name, getErrMsg(ret));
      return ret;
    }

    //停止旧策略的调度
    ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->DelStrategy(&names);
    if (ret != SUCCESS_X) {
      Error("delete strategy to schedule name:{} failed:{}", last_name, getErrMsg(ret));
      return ret;
    }

    //新增或更新新策略的调度
    ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->UpdateStrategyRecord(&record);
    if (ret != SUCCESS_X) {
      Error("update strategy record to schedule name:{} failed:{}", name, getErrMsg(ret));
      return ret;
    }
  } else {
    //新增或更新新策略的内容
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->UpdateStrategyContent(request);
    if (ret != SUCCESS_X) {
      Error("update strategy content to db name:{} failed:{}", name, getErrMsg(ret));
      return ret;
    }

    //获取最新的策略记录
    StrategyName new_name;
    new_name.set_name(name);
    StrategyRecord record;
    ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->GetStrategyRecord(&new_name, &record);
    if (ret != SUCCESS_X) {
      Error("get strategy record from db name:{} failed:{}", name, getErrMsg(ret));
      return ret;
    }

    //新增或更新新策略的调度
    ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->UpdateStrategyRecord(&record);
    if (ret != SUCCESS_X) {
      Error("update strategy record to schedule name:{} failed:{}", name, getErrMsg(ret));
      return ret;
    }
  }

  return ret;
}

int StrategyApp::DelStrategy(const StrategyNames* request, Empty* response) {
  //数据库批量删除
  int ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->DelStrategy(request);
  if (ret != SUCCESS_X) return ret;

  //删除策略成功则删除调度
  ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->DelStrategy(request);
  return ret;
}

int StrategyApp::PostStrategyStatus(const PostStrategyStatusReq* request, Empty* response) {
  //数据库单个更新，更新策略启用标志
  int ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->UpdateStrategyStatus(request);
  if (ret != SUCCESS_X) return ret;

  //更新策略成功则更新调度
  ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->UpdateStrategyStatus(request);
  return ret;
}

int StrategyApp::PostStrategyRun(const StrategyName* request, PostStrategyRunResp* response) {
  //手工运行策略
  int ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->RunStrategyOnce(request);
  response->set_name(request->name());
  response->set_run_timestamp(time(nullptr));
  response->set_error_msg(getErrMsg(ret));
  return SUCCESS_X;
}

void StrategyApp::flushInfoDBFunc() {
  int ret = 0;
  std::vector<StrategyDesc> runnedStrategys;

  Info("strategy info db flush thread started success");
  while (flushInfoDBThreadStatus_) {
    //周期刷新数据库
    // Info("strategy info db flush thread go to sleep {}ms", cfg_->flushInfoDBInterval);
    std::this_thread::sleep_for(std::chrono::milliseconds(cfg_->flushInfoDBInterval));

    //获取过去一段时间运行过的策略
    ret = StrategyScheduleHelper::GetInstance()->GetScheduler()->GetRunnedStrategysByTime(lastFlushTime_, runnedStrategys);
    if (ret != SUCCESS_X) {
      Error("get runned strategy by time:{} failed:{}", lastFlushTime_, getErrMsg(ret));
      continue;
    }
    // Info("strategy info db flush thread get {} runned strategy from lasttime:{}", runnedStrategys.size(), lastFlushTime_);

    //更新最后一次刷新数据库时间
    lastFlushTime_ = time(nullptr);

    //将运行过的策略更新到数据库
    for (auto& desc : runnedStrategys) {
      ret = StrategyInfoDBHelper::GetInstance()->GetInfoDB()->UpdateStrategyDesc(&desc);
      if (ret != SUCCESS_X) {
        Error("update strategy desc to db failed:{}", getErrMsg(ret));
      }
    }
  }
  Info("strategy info db flush thread stopped success");
}

IApp* CreateApp() { return StrategyApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
