#pragma once

#include <shared_mutex>

#include "internal/app/strategy/strategy_schedule.h"
#include "internal/pkg/config/schedulesimpleconf.h"
#include "third_party/ThreadPool/ThreadPool.h"

namespace xbrother {
namespace xboard {

class StrategyScheduleSimple : public IStrategySchedule {
  public:
  StrategyScheduleSimple();

  ~StrategyScheduleSimple() override;

  int Init(const std::string &conf) override;

  void SetDataTrigger(const std::shared_ptr<IQueue> &valueQueue) override;

  void SetEventTrigger(const std::shared_ptr<IQueue> &eventQueue) override;

  void SetSleepInterval(int sleepInterval) override;

  void SetSouthPlatform(ISouthPlatform *southPl) override;

  int Start() override;

  int Stop() override;

  int UpdateStrategyRecord(const StrategyRecord *request) override;

  int DelStrategy(const StrategyNames *request) override;

  int UpdateStrategyStatus(const PostStrategyStatusReq *request) override;

  int RunStrategyOnce(const StrategyName *request) override;

  int GetRunnedStrategysByTime(time_t lastRunTime, std::vector<StrategyDesc> &runnedStrategys) override;
  //获取 map中存储的策略描述
  int GetStrategyList(const GetStrategyListReq *request, GetStrategyListResp *response);

  int GetStrategyContent(const StrategyName *request, StrategyContent *response);

  public:
  int Control(const std::string &resID, const std::string &value);

  private:
  //运行策略函数
  int runStrategy(const std::string &name, int hms, bool once);

  //数据触发函数
  void dataTriggerFunc();

  //事件触发函数
  // void eventTriggerFunc();

  //时间触发函数
  void timeTriggerFunc();

  private:
  std::atomic<bool> isStarted;                 //调度器启动标志
  std::shared_ptr<SimpleScheduleConf> cfg_;    //调度器配置
  std::shared_ptr<IQueue> valueQueue_;         //数据触发
  std::shared_ptr<IQueue> eventQueue_;         //事件触发
  int sleepInterval_;                          //没数据时休眠时间
  ISouthPlatform *southPl_;                    //南向平台
  std::thread dataTriggerThread_;              //数据触发调度线程
  std::atomic<bool> dataTriggerThreadStatus_;  //数据触发调度线程状态
  // std::thread eventTriggerThread_;									//事件触发调度线程
  // std::atomic<bool> eventTriggerThreadStatus_;						//事件触发调度线程状态
  std::thread timeTriggerThread_;                                  //时间触发调度线程
  std::atomic<bool> timeTriggerThreadStatus_;                      //时间触发调度线程状态
  ThreadPool *pool_;                                               //线程池
  std::unordered_map<std::string, StrategyDesc> name2Desc_;        //策略名与策略描述映射
  std::unordered_map<std::string, StrategyContent> name2Content_;  //策略名与策略内容映射
  std::mutex mtxContent_;
  std::shared_mutex name2DescLock_;  //读写锁
#ifdef PUSHDIRECT
  std::mutex pushLock_;
#endif
};

}  // namespace xboard
}  // namespace xbrother
