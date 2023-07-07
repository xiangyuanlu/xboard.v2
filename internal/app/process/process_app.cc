#include "internal/app/process/process_app.h"

#include <nlohmann/json.hpp>

#include "configs/config_json.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

ProcessApp *ProcessApp::g_pProcessApp = new ProcessApp;

ProcessApp::ProcessApp() : isStarted(false), pool_(nullptr) {}

ProcessApp::~ProcessApp() {
#ifndef LIBGO
  if (pool_) delete pool_;
#endif
}

ProcessApp *ProcessApp::GetInstance() { return g_pProcessApp; }

int ProcessApp::Init(IAppContext *context) {
  int ret = 0;
  if (context == nullptr) {
    Error("context is null");
    return PARAMS_ERROR;
  }

  //根据环境配置组合生成process服务配置
  AppManager *appmgr = dynamic_cast<AppManager *>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf *appConf = appmgr->GetAppConfByName("process");
  if (appConf == nullptr) {
    Error("GetAppConfByName process return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<ProcessConf>(appConf->conf,
                                                            process_json, cfg_);

  //初始化处理器插件管理器
  pluginMgr_ = std::make_shared<ProcessPluginManager>();
  if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
                                       cfg_->processor_manager.processors,
                                       cfg_->processor_manager.plugin_path))) {
    Error("process plugin manager init failed:{}", getErrMsg(ret));
    return PLUGIN_INIT_ERROR;
  }
  Info("process plugin manager init success");

  //初始化处理器队列管理器
  queueMgr_ = std::make_shared<ProcessQueueManager>();
  if (!queueMgr_ || SUCCESS_X != (ret = queueMgr_->Init())) {
    Error("process queue manager init failed:{}", getErrMsg(ret));
    return QUEUE_INIT_ERROR;
  }
  Info("process queue manager init success");

#ifdef LIBGO
  //创建并启动协程池，设置最大协程数
  pool_ = co::AsyncCoroutinePool::Create();
  if (pool_ == nullptr) {
    Error("co::AsyncCoroutinePool::Create failed");
    return THREAD_CREATE_ERROR;
  }
  pool_->InitCoroutinePool(cfg_->threadPool.maxCoroutineCount);
  pool_->Start(cfg_->threadPool.minThreadNumber,
               cfg_->threadPool.maxThreadNumber);
#else
  //创建并启动线程池，设置最大线程数
  pool_ = new ThreadPool(cfg_->threadPool.maxThreadNumber);
  if (pool_ == nullptr) {
    Error("new ThreadPool failed");
    return THREAD_CREATE_ERROR;
  }
#endif

  return SUCCESS_X;
}

int ProcessApp::Start() {
  int ret = 0;
  if (!isStarted) {
    //创建并初始化所有的处理器
    ret = createProcessors();
    if (ret != SUCCESS_X) {
      Error("createProcessors failed");
      return ret;
    }

    Info("process app started success");
    isStarted = true;
  }

  return SUCCESS_X;
}

int ProcessApp::Stop() {
  if (isStarted) {
    //释放掉所有的处理器
    int ret = destroyProcessors();
    if (ret != SUCCESS_X) {
      Error("destroyProcessors failed");
      return ret;
    }

    Info("process app stopped success");
    isStarted = false;
  }

  return SUCCESS_X;
}

std::string ProcessApp::GetName() { return "process"; }

std::string ProcessApp::GetVersion() { return "0.0.1"; }

int ProcessApp::Subscribe(const QueueConf *conf,
                          std::shared_ptr<IQueue> &queue) {
  //队列已创建直接返回，未创建则创建队列
  queueMgr_->FindQueueByName(conf->topic, conf->queue, queue);
  if (queue == nullptr) {
    int ret = queueMgr_->CreateQueue(conf, queue);
    if (ret != SUCCESS_X) {
      Error("CreateQueue topic:{} queue:{} type:{} capacity:{} failed:{}",
            conf->topic, conf->queue, conf->type, conf->capacity,
            getErrMsg(ret));
      return ret;
    }
  }

  //将队列与处理器名管理起来（处理器叠加模式）
  setProcessorNameByQueue(queue, conf->processors);
  return SUCCESS_X;
}

void ProcessApp::UnSubscribe(const std::shared_ptr<IQueue> &queue) {
  queueMgr_->DeleteQueue(queue);
  delProcessorNameByQueue(queue);
}

int ProcessApp::AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) {
  return FUNCTION_NOT_EXIST_ERROR;
}

int ProcessApp::AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) {
  return FUNCTION_NOT_EXIST_ERROR;
}

#ifdef PUSHDIRECT
int ProcessApp::Publish(const std::string &topicName, const SpotValue &bv,
                        const std::vector<SpotValue> &svs) {
#ifdef LIBGO
  //向协程池投递任务
  pool_->Post(processTask, nullptr);
#else
  //向线程池投递任务
  pool_->enqueue(&ProcessApp::processFunc, this, topicName, bv, svs);
#endif
  return SUCCESS_X;
}
#else
int ProcessApp::Publish(const std::string &topicName, const std::string &data) {
#ifdef LIBGO
  //向协程池投递任务
  pool_->Post(processTask, nullptr);
#else
  //向线程池投递任务
  pool_->enqueue(&ProcessApp::processFunc, this, topicName, data);
#endif
  return SUCCESS_X;
}
#endif

#ifdef PUSHDIRECT
int ProcessApp::PushEvent(const std::string &topicName,
                          const EventInfo &eventInfo) {
#ifdef LIBGO
  //向协程池投递任务
  pool_->Post(processTask, nullptr);
#else
  //向线程池投递任务
  pool_->enqueue(&ProcessApp::processEventFunc, this, topicName, eventInfo);
#endif
  return SUCCESS_X;
}
#else
int ProcessApp::PushEvent(const std::string &topicName,
                          const std::string &data) {
#ifdef LIBGO
  //向协程池投递任务
  pool_->Post(processTask, nullptr);
#else
  //向线程池投递任务
  pool_->enqueue(&ProcessApp::processEventFunc, this, topicName, data);
#endif
  return SUCCESS_X;
}
#endif

int ProcessApp::createProcessors() {
  int ret = 0;
  auto processorsConf = pluginMgr_->GetProcessorsConf();
  for (auto &conf : processorsConf->processors) {
    //创建处理器
    std::shared_ptr<Processor> processor = std::make_shared<Processor>();
    ret = pluginMgr_->CreateProcessor(conf.name, processor);
    if (ret != SUCCESS_X) {
      Error("CreateProcessor processorName:{} failed:{}", conf.name,
            getErrMsg(ret));
      return ret;
    }
    Info("CreateProcessor processorName:{} success", conf.name);

    //初始化处理器
    ret = processor->InitProcessor();
    if (ret != SUCCESS_X) {
      Error("InitProcessor processorName:{} failed:{}", conf.name,
            getErrMsg(ret));
      return ret;
    }
    Info("InitProcessor processorName:{} success", conf.name);

    //管理处理器
    setProcessorByName(conf.name, processor);
  }

  return SUCCESS_X;
}

int ProcessApp::destroyProcessors() {
  // nameToProcessor_启动时加载，服务运行过程中不做修改，故不加锁
  int ret1 = 0;
  int ret2 = 0;
  //#ifdef LIBGO
  //			std::lock_guard<co_mutex> lock(nameToProcessorLock_);
  //#else
  //			std::lock_guard<std::mutex> lock(nameToProcessorLock_);
  //#endif
  for (auto &np : nameToProcessor_) {
    ret2 = np.second->FreeProcessor();  //释放掉处理器
    if (ret2 != SUCCESS_X) {
      ret1 = ret2;
      Error("FreeProcessor processorName:{} failed:{}", np.first,
            getErrMsg(ret2));
    } else {
      Info("FreeProcessor processorName:{} success", np.first);
    }
  }

  return ret1;
}

#ifdef PUSHDIRECT
int ProcessApp::processFunc(const std::string &topicName, const SpotValue &bv,
                            const std::vector<SpotValue> &svs) {
  //根据topic名查找对应的队列，如果没有则丢弃数据
  std::vector<std::shared_ptr<IQueue>> queues;
  queueMgr_->FindQueuesByTopic(topicName, queues);
  if (queues.empty()) {
    Error("cannot find queues by topic:{} failed:{}", topicName,
          getErrMsg(QUEUE_NOT_EXIST));
    return QUEUE_NOT_EXIST;
  }

  //判断队列是否满
  for (auto &queue : queues) {
    if (!queue || queue->IsFull()) {
      Error("publish to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
            getErrMsg(QUEUE_FULL_ERROR));
      return QUEUE_FULL_ERROR;
    }
  }

  int ret = 0;
  bool queueExist = false;
  std::vector<std::string> processorNames;
  std::vector<std::shared_ptr<Processor>> processors;

  //每个队列做数据处理并推送给下游
  for (auto &queue : queues) {
    //根据队列名获取处理器名
    queueExist = getProcessorNameByQueue(queue, processorNames);
    if (!queueExist) continue;

    //如果队列配置处理器，则将数据应用于各个处理器并写入队列
    // SpotValue *tmpBV = new SpotValue(bv);
    // std::vector<SpotValue> *tmpSVS = new std::vector<SpotValue>(svs);

    std::shared_ptr<SpotValue> tmpBV = std::make_shared<SpotValue>(bv);
    std::shared_ptr<std::vector<SpotValue>> tmpSVS =
        std::make_shared<std::vector<SpotValue>>(svs);
    if (!processorNames.empty()) {
      //根据处理器名获取处理器并执行处理
      getProcessorByName(processorNames, processors);
      for (auto &processor : processors) {
        // data在处理器可修改，最终输出所有处理器处理后的结果
        // Process根据需要产生新数据，通过this转发到下游处理
        ret = processor->Process(tmpBV.get(), tmpSVS.get(), this);
        if (ret != SUCCESS_X) {
          Error("process queue:{} failed:{}", queueMgr_->GetQueueName(queue),
                getErrMsg(ret));
          // delete tmpBV;
          // delete tmpSVS;
          return ret;
        }
      }
    }

    //队列满，写入失败，数据丢弃
    if (queueMgr_->IsQueueExist(queue)) {
      std::lock_guard<std::mutex> lock(pushLock_);
      if (queue->FreeSize() < 2) {
        Error("Push to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
              getErrMsg(QUEUE_FULL_ERROR));
        // delete tmpBV;
        // delete tmpSVS;
        return QUEUE_FULL_ERROR;
      }
      // queue->Push((std::uintptr_t)tmpBV);
      // queue->Push((std::uintptr_t)tmpSVS);
      std::shared_ptr<SpotValueWrapper> wrapper =
          std::make_shared<SpotValueWrapper>(tmpBV, tmpSVS);
      queue->Push(wrapper);
    }
  }

  return SUCCESS_X;
}
#else
int ProcessApp::processFunc(const std::string &topicName,
                            const std::string &data) {
  //根据topic名查找对应的队列，如果没有则丢弃数据
  std::vector<std::shared_ptr<IQueue>> queues;
  queueMgr_->FindQueuesByTopic(topicName, queues);
  if (queues.empty()) {
    Error("cannot find queues by topic:{} failed:{}", topicName,
          getErrMsg(QUEUE_NOT_EXIST));
    return QUEUE_NOT_EXIST;
  }

  //判断队列是否满
  for (auto &queue : queues) {
    if (!queue || queue->IsFull()) {
      Error("publish to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
            getErrMsg(QUEUE_FULL_ERROR));
      return QUEUE_FULL_ERROR;
    }
  }

  int ret = 0;
  std::string tmpData;
  bool queueExist = false;
  std::vector<std::string> processorNames;
  std::vector<std::shared_ptr<Processor>> processors;

  //每个队列做数据处理并推送给下游
  for (auto &queue : queues) {
    //根据队列名获取处理器名
    queueExist = getProcessorNameByQueue(queue, processorNames);
    if (!queueExist) continue;

    //如果队列配置处理器，则将数据应用于各个处理器并写入队列
    tmpData = data;
    if (!processorNames.empty()) {
      //根据处理器名获取处理器并执行处理
      getProcessorByName(processorNames, processors);
      for (auto &processor : processors) {
        // data在处理器可修改，最终输出所有处理器处理后的结果
        // Process根据需要产生新数据，通过this转发到下游处理
        ret = processor->Process(tmpData, this);
        if (ret != SUCCESS_X) {
          Error("process queue:{} failed:{}", queueMgr_->GetQueueName(queue),
                getErrMsg(ret));
          return ret;
        }
      }
    }

    //队列满，写入失败，数据丢弃
    if (queueMgr_->IsQueueExist(queue)) {
      if (!queue->Push(tmpData)) {
        Error("Push to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
              getErrMsg(QUEUE_FULL_ERROR));
        return QUEUE_FULL_ERROR;
      }
    }
  }

  return SUCCESS_X;
}
#endif

#ifdef PUSHDIRECT
int ProcessApp::processEventFunc(const std::string &topicName,
                                 const EventInfo &eventInfo) {
  //根据topic名查找对应的队列，如果没有则丢弃数据
  std::vector<std::shared_ptr<IQueue>> queues;
  queueMgr_->FindQueuesByTopic(topicName, queues);
  if (queues.empty()) {
    Error("cannot find queues by topic:{} failed:{}", topicName,
          getErrMsg(QUEUE_NOT_EXIST));
    return QUEUE_NOT_EXIST;
  }

  //判断队列是否满
  for (auto &queue : queues) {
    if (!queue || queue->IsEventFull()) {
      Error("publish to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
            getErrMsg(QUEUE_FULL_ERROR));
      return QUEUE_FULL_ERROR;
    }
  }

  int ret = 0;
  bool queueExist = false;
  std::vector<std::string> processorNames;

  //每个队列做数据处理并推送给下游
  for (auto &queue : queues) {
    //根据队列名获取处理器名
    queueExist = getProcessorNameByQueue(queue, processorNames);
    if (!queueExist) continue;

    //队列满，写入失败，数据丢弃
    if (queueMgr_->IsQueueExist(queue)) {
      std::lock_guard<std::mutex> lock(pushLock_);
      if (queue->FreeEventSize() < 2) {
        Error("Push to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
              getErrMsg(QUEUE_FULL_ERROR));
        return QUEUE_FULL_ERROR;
      }
      std::shared_ptr<EventInfo> eventPtr =
          std::make_shared<EventInfo>(eventInfo);
      queue->PushEvent(eventPtr);
    }
  }

  return SUCCESS_X;
}
#else
int ProcessApp::processEventFunc(const std::string &topicName,
                                 const std::string &data) {
  //根据topic名查找对应的队列，如果没有则丢弃数据
  std::vector<std::shared_ptr<IQueue>> queues;
  queueMgr_->FindQueuesByTopic(topicName, queues);
  if (queues.empty()) {
    Error("cannot find queues by topic:{} failed:{}", topicName,
          getErrMsg(QUEUE_NOT_EXIST));
    return QUEUE_NOT_EXIST;
  }

  //判断队列是否满
  for (auto &queue : queues) {
    if (!queue || queue->IsEventFull()) {
      Error("publish to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
            getErrMsg(QUEUE_FULL_ERROR));
      return QUEUE_FULL_ERROR;
    }
  }

  int ret = 0;
  std::string tmpData;
  bool queueExist = false;
  std::vector<std::string> processorNames;
  std::vector<std::shared_ptr<Processor>> processors;

  //每个队列做数据处理并推送给下游
  for (auto &queue : queues) {
    //根据队列名获取处理器名
    queueExist = getProcessorNameByQueue(queue, processorNames);
    if (!queueExist) continue;

    //如果队列配置处理器，则将数据应用于各个处理器并写入队列
    tmpData = data;

    //队列满，写入失败，数据丢弃
    if (queueMgr_->IsQueueExist(queue)) {
      if (!queue->PushEvent(tmpData)) {
        Error("Push to queue:{} failed:{}", queueMgr_->GetQueueName(queue),
              getErrMsg(QUEUE_FULL_ERROR));
        return QUEUE_FULL_ERROR;
      }
    }
  }

  return SUCCESS_X;
}
#endif

void ProcessApp::setProcessorByName(
    const std::string &name, const std::shared_ptr<Processor> &processor) {
  // nameToProcessor_启动时加载，服务运行过程中不做修改，故不加锁
  // nameToProcessorLock_.lock();
  nameToProcessor_[name] = processor;
  // nameToProcessorLock_.unlock();
}

void ProcessApp::getProcessorByName(
    const std::vector<std::string> &names,
    std::vector<std::shared_ptr<Processor>> &processors) {
  // nameToProcessor_启动时加载，服务运行过程中不做修改，故不加锁
  int i = 0;
  processors.resize(names.size());
  // nameToProcessorLock_.lock();
  for (auto &name : names) {
    processors[i++] = nameToProcessor_[name];
  }
  // nameToProcessorLock_.unlock();
}

void ProcessApp::setProcessorNameByQueue(
    const std::shared_ptr<IQueue> &queue,
    const std::vector<std::string> &names) {
  // queueToProcessorNames_在下游订阅时修改，一般在下游服务启动时执行一次订阅，故设置读写锁
#ifdef LIBGO
  queueToProcessorNamesLock_.writer().lock();
#else
  queueToProcessorNamesLock_.lock();
#endif

  auto it = queueToProcessorNames_.find(queue);
  if (it == queueToProcessorNames_.end()) {
    queueToProcessorNames_[queue] = std::unordered_map<std::string, bool>();
    it = queueToProcessorNames_.find(queue);
  }
  for (auto &name : names) {  //重复订阅队列，处理器叠加
    it->second[name] = true;
  }

#ifdef LIBGO
  queueToProcessorNamesLock_.writer().unlock();
#else
  queueToProcessorNamesLock_.unlock();
#endif
}

bool ProcessApp::getProcessorNameByQueue(const std::shared_ptr<IQueue> &queue,
                                         std::vector<std::string> &names) {
  names.clear();

  // queueToProcessorNames_在下游订阅时修改，一般在下游服务启动时执行一次订阅，故设置读写锁
#ifdef LIBGO
  queueToProcessorNamesLock_.reader().lock();
#else
  queueToProcessorNamesLock_.lock_shared();
#endif

  bool find = false;
  auto it = queueToProcessorNames_.find(queue);
  if (it != queueToProcessorNames_.end()) {
    find = true;
    names.reserve(it->second.size());
    for (auto &it2 : it->second) {
      names.emplace_back(it2.first);
    }
  }

#ifdef LIBGO
  queueToProcessorNamesLock_.reader().unlock();
#else
  queueToProcessorNamesLock_.unlock_shared();
#endif

  return find;
}

void ProcessApp::delProcessorNameByQueue(const std::shared_ptr<IQueue> &queue) {
  // queueToProcessorNames_在下游订阅时修改，一般在下游服务启动时执行一次订阅，故设置读写锁
#ifdef LIBGO
  queueToProcessorNamesLock_.writer().lock();
#else
  queueToProcessorNamesLock_.lock();
#endif

  queueToProcessorNames_.erase(queue);

#ifdef LIBGO
  queueToProcessorNamesLock_.writer().unlock();
#else
  queueToProcessorNamesLock_.unlock();
#endif
}

IApp *CreateApp() { return ProcessApp::GetInstance(); }

}  // namespace xboard
}  // namespace xbrother
