#pragma once

#include <atomic>

#include "internal/app/app.h"
#include "internal/app/process/process_impl.h"
#include "internal/app/process/process_plugin_manager.h"
#include "internal/app/process/process_queue_manager.h"
#include "internal/pkg/platform/platform.h"
#include "pkg/boarddef/platform.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <shared_mutex>

#include "third_party/ThreadPool/ThreadPool.h"
#endif

namespace xbrother {
namespace xboard {

class ProcessApp : public IApp, public IBroker {
 public:
  ProcessApp();

  ~ProcessApp() override;

  static ProcessApp *GetInstance();

  int Init(IAppContext *context) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

  int Subscribe(const QueueConf *conf, std::shared_ptr<IQueue> &queue) override;

  void UnSubscribe(const std::shared_ptr<IQueue> &queue) override;
  int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) override;
  int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) override;

#ifdef PUSHDIRECT
  int Publish(const std::string &topicName, const SpotValue &bv, const std::vector<SpotValue> &svs) override;
  int PushEvent(const std::string &topicName, const EventInfo &eventInfo) override;
#else
  int Publish(const std::string &topicName, const std::string &data) override;
  int PushEvent(const std::string &topicName, const std::string &data) override;
#endif
  // void RegisterCollectApp(ISouthPlatform* collectApp);
  // void RegisterNorthApp(INorthPlatform* northApp);

 private:
  //遍历每个处理器配置，创建并初始化处理器
  int createProcessors();

  //释放掉所有的处理器
  int destroyProcessors();

  //做数据处理函数并往topic对应的队列推数据
#ifdef PUSHDIRECT
  int processFunc(const std::string &topicName, const SpotValue &bv, const std::vector<SpotValue> &svs);
#else
  int processFunc(const std::string &topicName, const std::string &data);
#endif

#ifdef PUSHDIRECT
  int processEventFunc(const std::string &topicName, const EventInfo &eventInfo);
#else
  int processEventFunc(const std::string &topicName, const std::string &data);
#endif

  //根据处理器名设置processor
  void setProcessorByName(const std::string &name, const std::shared_ptr<Processor> &processor);

  //获取相应处理器名的processor
  void getProcessorByName(const std::vector<std::string> &names, std::vector<std::shared_ptr<Processor>> &processors);

  //根据队列设置处理器名
  void setProcessorNameByQueue(const std::shared_ptr<IQueue> &queue, const std::vector<std::string> &names);

  //获取相应队列的处理器名
  bool getProcessorNameByQueue(const std::shared_ptr<IQueue> &queue, std::vector<std::string> &names);

  //删除队列及处理器名
  void delProcessorNameByQueue(const std::shared_ptr<IQueue> &queue);

 private:
  static ProcessApp *g_pProcessApp;                  //处理服务单例
  std::atomic<bool> isStarted;                       // process启动标志
  std::shared_ptr<ProcessConf> cfg_;                 // process配置
  std::shared_ptr<ProcessPluginManager> pluginMgr_;  //处理器插件管理器
  std::shared_ptr<ProcessQueueManager> queueMgr_;    //处理器队列管理器
  std::unordered_map<std::shared_ptr<IQueue>, std::unordered_map<std::string, bool>>
      queueToProcessorNames_;                                                    //队列与处理器名映射
  std::unordered_map<std::string, std::shared_ptr<Processor>> nameToProcessor_;  //处理器名与处理器映射
#ifdef LIBGO
  co_rwmutex queueToProcessorNamesLock_;  //读写锁
  // co_mutex nameToProcessorLock_;
  // //互斥锁
  co::AsyncCoroutinePool *pool_;  //协程池
#else
  std::shared_mutex queueToProcessorNamesLock_;  //读写锁
  // std::mutex nameToProcessorLock_;
  // //互斥锁
  ThreadPool *pool_;  //线程池
#endif
#ifdef PUSHDIRECT
  std::mutex pushLock_;
#endif
};

#ifdef __cplusplus
extern "C" {
#endif
IApp *CreateApp();
#ifdef __cplusplus
}
#endif

}  // namespace xboard
}  // namespace xbrother
