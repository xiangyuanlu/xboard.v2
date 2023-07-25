#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "internal/pkg/queue/queue.h"
#include "pkg/boarddef/blob_info.h"
#include "pkg/boarddef/spot_value.h"

//北向平台提供给北向代理的回调接口
class INorthPlatform {
 public:
  //订阅测点队列，实时推送测点，为了优化性能arm平台测点队列是指针，需订阅方释放，否则内存泄露
  //--queue返回的测点队列
  virtual int SubscribeValue(std::shared_ptr<xbrother::IQueue> &queue) = 0;

  virtual int SubscribeValues(std::vector<std::shared_ptr<xbrother::IQueue>> &queueVec) = 0;
  //退订测点队列
  virtual void UnSubscribeValue(const std::shared_ptr<xbrother::IQueue> &queue) = 0;

  //订阅事件队列，queue返回的事件队列
  virtual int SubscribeEvent(std::shared_ptr<xbrother::IQueue> &queue) = 0;

  //退订事件队列
  virtual void UnSubscribeEvent(const std::shared_ptr<xbrother::IQueue> &queue) = 0;

  //获取一组测点的实时采集值，实现时务必通过push_back往values写数据，周期推送测点或初始化获取全量测点
  //--ids一组测点ID
  //--values返回的测点值及状态

  virtual int GetSnapValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;

  //获取一组测点的历史值
  //--ids测点ID
  //--begin开始时间
  //--end结束时间
  //--res2values返回的测点历史值

  virtual int GetHistoryValue(std::vector<std::string> &ids, uint64_t begin, uint64_t end,
                              std::unordered_map<std::string, std::vector<SpotValue>> &res2values) = 0;

  //订阅事件队列，实时推送事件，为了优化性能arm平台事件队列是指针，需订阅方释放，否则内存泄露
  //--queue返回的事件队列
  // virtual int SubscribeAlarm(std::shared_ptr<xbrother::IQueue> &queue) = 0;

  //获取历史告警
  //--begin开始时间
  //--end结束时间
  //--alarms返回的历史告警列表

  // virtual int GetHistAlarm(uint64_t begin, uint64_t end, std::vector<Alarm> &alarms) = 0;

  //告警设置，对于下层支持告警确认、受理需要调用此接口
  // virtual int SetAlarm(const std::string &json) = 0;

  //设置测点值
  //--spot_id测点ID（拼接后的ID，包含board_id）
  //--value测点值
  virtual int Control(const std::string &spot_id, const std::string &value) = 0;

  virtual int EventConfir(const std::string &eventID, const string &type) = 0;

  virtual IBlobPusher *BlobPusherCreate() = 0;
  virtual int BlobPusherDestory(IBlobPusher *bp) = 0;

  //通用南向接口
  virtual int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) = 0;
  //通用北向接口
  virtual int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) = 0;
};
