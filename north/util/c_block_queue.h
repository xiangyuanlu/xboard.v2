#pragma once
#include <condition_variable>
#include <mutex>
#include <queue>
//消费阻塞队列(消费时阻塞,生产不阻塞->有资源时正常获取,无资源时阻塞
template <typename T>
class CBlockQueue {
 public:
  CBlockQueue();
  ~CBlockQueue();

  bool Empty();
  int Size();

  T Front();
  void Push(const T &item);
  bool Pop(T &item);
  void Clear();
  void Flush();
  void Close();

 private:
  bool m_isClose;
  std::queue<T> m_queue;
  std::mutex m_mutex;
  std::condition_variable m_noEmptyVar;  // queue非空
};

template <typename T>
CBlockQueue<T>::CBlockQueue() : m_isClose(false) {}

template <typename T>
CBlockQueue<T>::~CBlockQueue() {
  Close();
}

template <typename T>
bool CBlockQueue<T>::Empty() {
  std::unique_lock<std::mutex> locker(m_mutex);
  return m_queue.empty();
}

template <typename T>
int CBlockQueue<T>::Size() {
  std::unique_lock<std::mutex> locker(m_mutex);
  return m_queue.size();
}

template <typename T>
T CBlockQueue<T>::Front() {
  std::unique_lock<std::mutex> locker(m_mutex);
  return m_queue.front();
}

template <typename T>
void CBlockQueue<T>::Push(const T &item) {
  std::unique_lock<std::mutex> locker(m_mutex);
  m_queue.push(item);
  m_noEmptyVar.notify_one();
}

//总是给一个队头元素,队空时无限阻塞(TODO:超时时返回false
//保持队列中至少有一个元素,返回false时一定没有获取到
template <typename T>
bool CBlockQueue<T>::Pop(T &item) {
  std::unique_lock<std::mutex> locker(m_mutex);
  //总是判空:当多个线程等待时,可能被其他线程唤起
  while (m_queue.empty()) {
    m_noEmptyVar.wait(locker);
    if (m_isClose) return false;
  }
  item = m_queue.front();
  if (m_queue.size() > 1) {
    m_queue.pop();
  }
  return true;
}

template <typename T>
void CBlockQueue<T>::Clear() {
  std::unique_lock<std::mutex> locker(m_mutex);
  std::queue<T> empty;
  std::swap(empty, m_queue);
}

template <typename T>
void CBlockQueue<T>::Flush() {
  std::unique_lock<std::mutex> locker(m_mutex);
  m_noEmptyVar.notify_one();
}

template <typename T>
void CBlockQueue<T>::Close() {
  {
    std::unique_lock<std::mutex> locker(m_mutex);
    Clear();
    m_isClose = true;
  }
  m_noEmptyVar.notify_all();
}