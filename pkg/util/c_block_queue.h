#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <queue>

namespace xbrother {
namespace util {

//消费阻塞队列(消费时阻塞,生产不阻塞->有资源时正常获取,无资源时等待
template <typename T>
class CBlockQueue {
 public:
  CBlockQueue(int64_t delay = 5000);
  ~CBlockQueue();

  bool Empty();
  int Size();
  void SetDelay(int64_t delay);

  T Front();
  void Push(const T &item);
  bool Pop(T &item);
  void Pop();
  void Clear();
  void Flush();
  void Close();

 private:
  std::atomic<bool> m_isClose;
  int64_t delay;  // pop等待时间,毫秒
  std::queue<T> m_queue;
  std::mutex m_mutex;
  std::condition_variable m_noEmptyVar;  // queue非空
};

template <typename T>
CBlockQueue<T>::CBlockQueue(int64_t _delay) : m_isClose(false), delay(_delay) {}

template <typename T>
CBlockQueue<T>::~CBlockQueue() {
  Close();
}

template <typename T>
bool CBlockQueue<T>::Empty() {
  std::lock_guard<std::mutex> locker(m_mutex);
  return m_queue.empty();
}

template <typename T>
int CBlockQueue<T>::Size() {
  std::lock_guard<std::mutex> locker(m_mutex);
  return m_queue.size();
}

template <typename T>
void CBlockQueue<T>::SetDelay(int64_t _delay) {
  std::lock_guard<std::mutex> locker(m_mutex);
  delay = _delay;
}

//获取队头元素，阻塞
template <typename T>
T CBlockQueue<T>::Front() {
  std::unique_lock<std::mutex> locker(m_mutex);
  while (m_queue.empty()) {
    m_noEmptyVar.wait(locker);  // NOSONAR
    if (m_isClose) return T();
  }
  return m_queue.front();
}

template <typename T>
void CBlockQueue<T>::Push(const T &item) {
  std::lock_guard<std::mutex> locker(m_mutex);
  m_queue.push(item);
  m_noEmptyVar.notify_one();
}

//尝试pop并给一个队头元素,等待
template <typename T>
bool CBlockQueue<T>::Pop(T &item) {
  std::unique_lock<std::mutex> locker(m_mutex);
  if (m_queue.empty()) {
    m_noEmptyVar.wait_for(locker, std::chrono::milliseconds(delay));
  }
  if (m_queue.empty() || m_isClose) return false;
  item = m_queue.front();
  m_queue.pop();
  return true;
}

//弹出元素，阻塞
template <typename T>
void CBlockQueue<T>::Pop() {
  std::unique_lock<std::mutex> locker(m_mutex);
  //总是判空:当多个线程等待时,可能被其他线程唤起
  while (m_queue.empty()) {
    m_noEmptyVar.wait(locker);  // NOSONAR
    if (m_isClose) return;
  }
  m_queue.pop();
}

template <typename T>
void CBlockQueue<T>::Clear() {
  std::lock_guard<std::mutex> locker(m_mutex);
  std::queue<T> empty;
  std::swap(empty, m_queue);
}

template <typename T>
void CBlockQueue<T>::Flush() {
  std::lock_guard<std::mutex> locker(m_mutex);
  m_noEmptyVar.notify_one();
}

template <typename T>
void CBlockQueue<T>::Close() {
  {
    std::lock_guard<std::mutex> locker(m_mutex);
    m_isClose = true;
  }
  m_noEmptyVar.notify_all();
}
}  // namespace util
}  // namespace xbrother