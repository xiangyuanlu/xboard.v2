#pragma once

#include <list>
#include <memory>
#include <shared_mutex>

#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {

class EventQueue {
 public:
  EventQueue();

  explicit EventQueue(int capacity);

  ~EventQueue();

  bool Push(const EventInfo &eventInfo);

  bool Pop(EventInfo &eventInfo);

  bool IsFull();

  size_t FreeSize();

  size_t Size();

  bool IsEventFull();

  size_t FreeEventSize();

  size_t EventSize();

 private:
  std::list<EventInfo> m_eventList;  // list队列
  std::shared_mutex m_eventLock;     //互斥锁
  size_t m_eventSize;                //队列长度
  size_t m_eventCapacity;            //队列容量
};

}  // namespace xboard
}  // namespace xbrother
