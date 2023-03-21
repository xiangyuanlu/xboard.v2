#pragma once

#include <memory>
#include <string>

#include "../../../internal/app/event/event_struct.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {

class IQueue {
 public:
  IQueue() {}

  virtual ~IQueue() {}

#ifdef PUSHDIRECT
  virtual bool Push(const std::shared_ptr<SpotValueWrapper> &data) = 0;

  virtual bool Pop(std::shared_ptr<SpotValueWrapper> &data) = 0;

  virtual void PushWait(const std::shared_ptr<SpotValueWrapper> &data) = 0;

  virtual void PopWait(std::shared_ptr<SpotValueWrapper> &data) = 0;

  virtual bool PushEvent(const std::shared_ptr<EventInfo> &data) = 0;

  virtual bool PopEvent(std::shared_ptr<EventInfo> &data) = 0;
#else
  virtual bool Push(const std::string &data) = 0;

  virtual bool Pop(std::string &data) = 0;

  virtual bool PushEvent(const std::string &data) = 0;

  virtual bool PopEvent(std::string &data) = 0;

  virtual void PushWait(const std::string &data) = 0;

  virtual void PopWait(std::string &data) = 0;
#endif

  virtual bool IsFull() = 0;

  virtual size_t FreeSize() = 0;

  virtual size_t Size() = 0;

  virtual bool IsEventFull() = 0;

  virtual size_t FreeEventSize() = 0;

  virtual size_t EventSize() = 0;
};

}  // namespace xbrother
