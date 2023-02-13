#include "internal/app/strategy/strategy_schedule_simple.h"

#include "configs/config_json.h"
#include "internal/app/strategy/strategy_interprete_helper.h"
#include "internal/app/strategy/strategy_spot_cache.h"
#include "internal/pkg/env/env.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/time/x_format.h"

using internal::pkg::proto::common::PushValueReq;

namespace xbrother {
namespace xboard {

StrategyScheduleSimple::StrategyScheduleSimple()
    : isStarted(false), southPl_(nullptr), pool_(nullptr) {}

StrategyScheduleSimple::~StrategyScheduleSimple() {
  if (pool_) delete pool_;
}

int StrategyScheduleSimple::Init(const std::string &conf) {
  int ret = 0;

  //根据环境配置组合生成策略简易调度器配置
  xbrother::EnvVar::GetInstance()->CombineConf<SimpleScheduleConf>(
      conf, schedule_simple_json, cfg_);

  //创建并启动线程池，设置最大线程数
  pool_ = new ThreadPool(cfg_->threadPool.maxThreadNumber);
  if (pool_ == nullptr) {
    Error("new ThreadPool failed");
    return THREAD_CREATE_ERROR;
  }

  //初始化策略解释器
  ret = StrategyInterpreteHelper::GetInstance()->Init(&cfg_->interprete);
  if (ret != SUCCESS_X) {
    Error("strategy interprete helper init failed:{}", getErrMsg(ret));
  }
  Info("strategy interprete helper init success");

  // resource::SHRCenter::GetInstance().Attach(std::shared_ptr<StrategySpotCache>(StrategySpotCache::GetInstance()));

  return ret;
}

void StrategyScheduleSimple::SetDataTrigger(
    const std::shared_ptr<IQueue> &valueQueue) {
  valueQueue_ = valueQueue;
}

void StrategyScheduleSimple::SetEventTrigger(
    const std::shared_ptr<IQueue> &eventQueue) {
  eventQueue_ = eventQueue;
}

void StrategyScheduleSimple::SetSleepInterval(int sleepInterval) {
  sleepInterval_ = sleepInterval;
}

void StrategyScheduleSimple::SetSouthPlatform(ISouthPlatform *southPl) {
  southPl_ = southPl;
}

int StrategyScheduleSimple::Start() {
  if (!isStarted) {
    //启动数据触发调度线程
    dataTriggerThreadStatus_ = true;
    dataTriggerThread_ =
        std::thread(&StrategyScheduleSimple::dataTriggerFunc, this);

    //启动事件触发调度线程
    // eventTriggerThreadStatus_ = true;
    // eventTriggerThread_ =
    // std::thread(&StrategyScheduleSimple::eventTriggerFunc, this);

    //启动时间触发调度线程
    if (cfg_->triggerPolicy.timeTrigger.enable) {
      timeTriggerThreadStatus_ = true;
      timeTriggerThread_ =
          std::thread(&StrategyScheduleSimple::timeTriggerFunc, this);
    }

    isStarted = true;
    Info("simple scheduler started success");
  }

  return SUCCESS_X;
}

int StrategyScheduleSimple::Stop() {
  if (isStarted) {
    //释放数据触发调度线程
    dataTriggerThreadStatus_ = false;
    dataTriggerThread_.join();

    //释放事件触发调度线程
    // eventTriggerThreadStatus_ = false;
    // eventTriggerThread_.join();

    //释放时间触发调度线程
    if (cfg_->triggerPolicy.timeTrigger.enable) {
      timeTriggerThreadStatus_ = false;
      timeTriggerThread_.join();
    }

    isStarted = false;
    Info("simple scheduler stopped success");
  }

  return SUCCESS_X;
}

int StrategyScheduleSimple::UpdateStrategyRecord(
    const StrategyRecord *request) {
  //更新策略名与描述映射
  name2DescLock_.lock();
  auto it = name2Desc_.find(request->desc().name());
  if (it == name2Desc_.end()) {
    name2Desc_.emplace(request->desc().name(), request->desc());
  } else {
    it->second.CopyFrom(request->desc());
  }
  name2DescLock_.unlock();

  {
    std::lock_guard<std::mutex> lock(mtxContent_);
    auto it = name2Content_.find(request->content().name());
    if (it == name2Content_.end()) {
      name2Content_.emplace(request->content().name(), request->content());
    } else {
      it->second.CopyFrom(request->content());
    }
  }
  //更新解释器
  int ret =
      StrategyInterpreteHelper::GetInstance()->GetInterpreter()->UpdateStrategy(
          request);
  if (ret != SUCCESS_X) {
    Error("strategy interprete update name:{} failed:{}",
          request->desc().name(), getErrMsg(ret));
  }
  return ret;
}

int StrategyScheduleSimple::DelStrategy(const StrategyNames *request) {
  //删除策略名与描述映射
  name2DescLock_.lock();
  int size = request->names_size();
  for (int i = 0; i < size; ++i) {
    auto it = name2Desc_.find(request->names(i));
    if (it != name2Desc_.end()) {
      name2Desc_.erase(it);
    }
  }
  name2DescLock_.unlock();

  {
    std::lock_guard<std::mutex> lock(mtxContent_);
    for (int i = 0; i < size; ++i) {
      if (0 != name2Content_.count(request->names(i))) {
        name2Content_.erase(request->names(i));
      }
    }
  }
  //更新解释器
  int ret =
      StrategyInterpreteHelper::GetInstance()->GetInterpreter()->DelStrategy(
          request);
  if (ret != SUCCESS_X) {
    Error("strategy interprete delete failed:{}", getErrMsg(ret));
  }
  return ret;
}

int StrategyScheduleSimple::UpdateStrategyStatus(
    const PostStrategyStatusReq *request) {
  //定位策略是否存在
  std::unique_lock<std::shared_mutex> lock(name2DescLock_);
  auto it = name2Desc_.find(request->name());
  if (it == name2Desc_.end()) {
    return NOT_EXIST_ERROR;
  }

  //存在则更新开启标志
  it->second.set_enable(request->enable());
  return SUCCESS_X;
}

int StrategyScheduleSimple::RunStrategyOnce(const StrategyName *request) {
  return runStrategy(request->name(), util::OffsetTimeFromZero(time(nullptr)),
                     true);
}

int StrategyScheduleSimple::GetRunnedStrategysByTime(
    time_t lastRunTime, std::vector<StrategyDesc> &runnedStrategys) {
  runnedStrategys.clear();
  name2DescLock_.lock_shared();
  for (auto &it : name2Desc_) {
    if (it.second.run_timestamp() >= static_cast<uint64_t>(lastRunTime)) {
      runnedStrategys.emplace_back(it.second);
    }
  }
  name2DescLock_.unlock_shared();
  return SUCCESS_X;
}

int StrategyScheduleSimple::Control(const std::string &resID,
                                    const std::string &value) {
  return southPl_->Control(resID, value);
}

int StrategyScheduleSimple::runStrategy(const std::string &name, int hms,
                                        bool once) {
  bool find = false;
  bool enable = false;

  //定位策略是否存在
  name2DescLock_.lock_shared();
  auto it = name2Desc_.find(name);
  if (it != name2Desc_.end()) {
    find = true;
    enable = it->second.enable();
  }
  name2DescLock_.unlock_shared();

  //策略不存在
  if (!find) return NOT_EXIST_ERROR;

  //必须设置开启标志才能后台长期运行策略
  if (!once && !enable) return SUCCESS_X;

  //解释器执行策略
  int ret =
      StrategyInterpreteHelper::GetInstance()->GetInterpreter()->RunStrategy(
          name, hms,
          std::bind(&StrategyScheduleSimple::Control, this,
                    std::placeholders::_1, std::placeholders::_2));

  //将执行结果更新到策略名与描述映射
  name2DescLock_.lock();
  it = name2Desc_.find(name);
  if (it != name2Desc_.end()) {
    it->second.set_run_timestamp(time(nullptr));
    it->second.set_run_status(ret);
    it->second.set_error_msg(getErrMsg(ret));
    //即使执行失败，但运行状态，应该是正常。
    if (CONDITION_NOT_SATISFIED == ret) it->second.set_run_status(SUCCESS_X);
  }
  name2DescLock_.unlock();

  return ret;
}

void StrategyScheduleSimple::dataTriggerFunc() {
  int ret, size = 0;
  bool hasValue = false;
  std::vector<std::string> resources;
  std::vector<std::string> strategyNames;

#ifdef PUSHDIRECT
  // uintptr_t bvPtr;
  // uintptr_t svsPtr;
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  std::string data;
  PushValueReq request;
  SpotValue spotValue;
#endif

  Info("strategy data trigger thread started success");
  while (dataTriggerThreadStatus_) {
#ifdef PUSHDIRECT
    pushLock_.lock();
    hasValue = valueQueue_->Pop(wrapper);
    pushLock_.unlock();
#else
    hasValue = valueQueue_->Pop(data);
#endif

    //队列没数据则休眠
    if (!hasValue) {
      // Info("strategy data trigger thread has no data to consume, waiting for
      // queue data...");
      std::this_thread::sleep_for(std::chrono::milliseconds(sleepInterval_));
      continue;
    }

#ifdef PUSHDIRECT
    size = wrapper->spotvalues->size();
    resources.resize(size);
    for (int i = 0; i < size; ++i) {
      StrategySpotCache::GetInstance()->Set((*wrapper->spotvalues)[i]);
      resources[i] = (*wrapper->spotvalues)[i].resource_id;
    }
    // if (bv) delete bv;
    // if (svs) delete svs;
#else
    //解包队列数据
    if (!request.ParseFromString(data)) {
      Error("ParseFromString failed");
      continue;
    }

    //转换成内部结构，并缓存最近一次测点值
    size = request.spots_size();
    resources.resize(size);
    for (int i = 0; i < size; ++i) {
      SpotValue_Proto2Agent(request.spots(i), &spotValue);
      StrategySpotCache::GetInstance()->Set(spotValue);
      resources[i] = spotValue.resource_id;
    }
#endif

    //如果开启数据触发策略，则找到满足条件的策略执行之
    if (cfg_->triggerPolicy.dataTrigger.enable) {
      ret = StrategyInterpreteHelper::GetInstance()
                ->GetInterpreter()
                ->GetStrategyTriggerdBySpot(resources, strategyNames);
      if (ret != SUCCESS_X) {
        Error("strategy interprete GetStrategyTriggerdBySpot failed:{}",
              getErrMsg(ret));
        continue;
      }

      //往线程池投递策略执行任务
      int hms = util::OffsetTimeFromZero(time(nullptr));
      for (auto &name : strategyNames) {
        pool_->enqueue(
            [name, hms, this] { this->runStrategy(name, hms, false); });
      }
    }
  }
  Info("strategy data trigger thread stopped success");
}

// void StrategyScheduleSimple::eventTriggerFunc() {
//}

void StrategyScheduleSimple::timeTriggerFunc() {
  int ret = 0;
  time_t curTime = 0;
  std::vector<std::string> strategyNames;

  Info("strategy time trigger thread started success");
  while (timeTriggerThreadStatus_) {
    //休眠时间触发周期（毫秒）
    // Info("strategy time trigger thread go to sleep {}ms",
    // cfg_->triggerPolicy.timeTrigger.cycle);
    std::this_thread::sleep_for(
        std::chrono::milliseconds(cfg_->triggerPolicy.timeTrigger.cycle));
    curTime = time(nullptr);

    //获取满足条件的策略列表
    ret = StrategyInterpreteHelper::GetInstance()
              ->GetInterpreter()
              ->GetStrategyTriggerdByTime(curTime, strategyNames);
    if (ret != SUCCESS_X) {
      Error("strategy interprete GetStrategyTriggerdByTime failed:{}",
            getErrMsg(ret));
      continue;
    }

    //往线程池投递策略执行任务
    int hms = util::OffsetTimeFromZero(curTime);
    for (auto &name : strategyNames) {
      pool_->enqueue(
          [name, hms, this] { this->runStrategy(name, hms, false); });
    }
  }
  Info("strategy time trigger thread stopped success");
}

int StrategyScheduleSimple::GetStrategyList(const GetStrategyListReq *request,
                                            GetStrategyListResp *response) {
  //请求的分页码
  int number = request->number();
  //每页的容量
  int size = request->size();
  //偏移
  int off_set = size * (number - 1);
  name2DescLock_.lock();
  auto it = name2Desc_.begin();
  for (int i = 0; (i < off_set) && (it != name2Desc_.end()); i++) {
    it++;
  }

  for (int i = 0; (i < size) && (it != name2Desc_.end()); i++) {
    StrategyDesc *desc = response->add_strategy();
    desc->set_name(it->second.name());
    desc->set_create_timestamp(it->second.create_timestamp());
    desc->set_run_timestamp(it->second.run_timestamp());
    desc->set_run_status(it->second.run_status());
    desc->set_error_msg(it->second.error_msg());
    desc->set_enable(it->second.enable());
    it++;
  }
  response->set_total(name2Desc_.size());
  name2DescLock_.unlock();
  return SUCCESS_X;

  return 1;
}

int StrategyScheduleSimple::GetStrategyContent(const StrategyName *request,
                                               StrategyContent *response) {
  auto name_req = request->name();
  response->set_name(name_req);

  if (0 == name2Content_.count(name_req)) {
    return IS_EXIST_ERROR;
  }

  std::lock_guard<std::mutex> lock(mtxContent_);
  auto content_store = name2Content_.at(name_req);
  response->CopyFrom(content_store);

  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
