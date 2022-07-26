#pragma once

#include "internal/pkg/proto/strategy/strategy.pb.h"
#include "internal/pkg/queue/queue.h"
#include "pkg/boarddef/platform.h"

using internal::pkg::proto::strategy::GetStrategyListReq;
using internal::pkg::proto::strategy::GetStrategyListResp;
using internal::pkg::proto::strategy::PostStrategyStatusReq;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::StrategyDesc;
using internal::pkg::proto::strategy::StrategyName;
using internal::pkg::proto::strategy::StrategyNames;
using internal::pkg::proto::strategy::StrategyRecord;

namespace xbrother {
namespace xboard {

class IStrategySchedule {
  public:
  IStrategySchedule() {}

  virtual ~IStrategySchedule() {}

  virtual int Init(const std::string& conf) = 0;

  //设置数据触发队列
  virtual void SetDataTrigger(const std::shared_ptr<IQueue>& valueQueue) = 0;

  //设置事件触发队列
  virtual void SetEventTrigger(const std::shared_ptr<IQueue>& eventQueue) = 0;

  //设置休眠间隔
  virtual void SetSleepInterval(int sleepInterval) = 0;

  //设置南向平台
  virtual void SetSouthPlatform(ISouthPlatform* southPl) = 0;

  //启动调度
  virtual int Start() = 0;

  //停止调度
  virtual int Stop() = 0;

  //新增或修改某个策略的描述及内容详情
  virtual int UpdateStrategyRecord(const StrategyRecord* request) = 0;

  //批量删除策略
  virtual int DelStrategy(const StrategyNames* request) = 0;

  //启用或暂停策略的运行
  virtual int UpdateStrategyStatus(const PostStrategyStatusReq* request) = 0;

  //手工运行某个策略
  virtual int RunStrategyOnce(const StrategyName* request) = 0;

  //获取过去一段时间运行过的策略
  virtual int GetRunnedStrategysByTime(time_t lastRunTime, std::vector<StrategyDesc>& runnedStrategys) = 0;

  virtual int GetStrategyList(const GetStrategyListReq* request, GetStrategyListResp* response) = 0;

  virtual int GetStrategyContent(const StrategyName* request, StrategyContent* response) = 0;
};

}  // namespace xboard
}  // namespace xbrother
