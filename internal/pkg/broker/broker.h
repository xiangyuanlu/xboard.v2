#pragma once

#include <memory>

#include "internal/app/event/event_struct.h"
#include "internal/pkg/config/queueconf.h"
#include "internal/pkg/queue/queue.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {

class IBroker {
 public:
  IBroker() {}

  virtual ~IBroker() {}

  virtual int Subscribe(const QueueConf *conf, std::shared_ptr<IQueue> &queue) = 0;

  virtual void UnSubscribe(const std::shared_ptr<IQueue> &queue) = 0;

#ifdef PUSHDIRECT
  virtual int Publish(const std::string &topicName, const SpotValue &bv, const std::vector<SpotValue> &svs) = 0;
#else
  virtual int Publish(const std::string &topicName, const std::string &data) = 0;
#endif

#ifdef PUSHDIRECT
  virtual int PushEvent(const std::string &topicName, const EventInfo &eventInfo) = 0;
#else
  virtual int PushEvent(const std::string &topicName, const std::string &data) = 0;
#endif

  //通用南向路由接口
  virtual int AdvanceRPCSouth(const std::string &requestJsonStr, std::string &response) = 0;
  //通用北向路由接口
  virtual int AdvanceRPCNorth(const std::string &requestJsonStr, std::string &response) = 0;
};

}  // namespace xbrother
