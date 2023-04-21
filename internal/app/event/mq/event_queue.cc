#include "internal/app/event/mq/event_queue.h"

#include "internal/app/event/event_app.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

EventQueue::EventQueue() : m_eventSize(0), m_eventCapacity(0) {}

EventQueue::EventQueue(int capacity)
    : m_eventSize(0), m_eventCapacity(capacity) {}

EventQueue::~EventQueue() {}

bool EventQueue::Push(const EventInfo &eventInfo) {
  bool flag = false;
  m_eventLock.lock();
  if (m_eventSize < m_eventCapacity) {  //避免使用list.size()，时间复杂度O(N)
    m_eventList.emplace_back(eventInfo);
    ++m_eventSize;
    flag = true;
  } else {
    // Info("queue is full:{}", m_eventCapacity);
  }
  m_eventLock.unlock();
  return flag;
}

bool EventQueue::Pop(EventInfo &eventInfo) {
  bool flag = false;
  m_eventLock.lock();
  if (m_eventSize > 0) {  //避免使用list.size()，时间复杂度O(N)
    eventInfo = m_eventList.front();
    m_eventList.pop_front();
    --m_eventSize;
    flag = true;
  }
  m_eventLock.unlock();
  return flag;
}

bool EventQueue::IsFull() {
  bool isFull = false;
  m_eventLock.lock_shared();
  if (m_eventSize == m_eventCapacity) {
    isFull = true;
  }
  m_eventLock.unlock_shared();
  return isFull;
}

size_t EventQueue::FreeSize() {
  size_t size = 0;
  m_eventLock.lock_shared();
  size = m_eventCapacity - m_eventSize;
  m_eventLock.unlock_shared();
  return size;
}

size_t EventQueue::Size() {
  size_t size = 0;
  m_eventLock.lock_shared();
  size = m_eventSize;
  m_eventLock.unlock_shared();
  return size;
}

}  // namespace xboard
}  // namespace xbrother
