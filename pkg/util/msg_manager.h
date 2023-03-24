
#pragma once
#include <sys/prctl.h>

#include <map>
#include <memory>
#include <thread>

#include "c_block_queue.h"

namespace xbrother {
namespace util {

//消息管理,要求使用者在添加最后一个消息时使用AddLastMsg()或手动Remove消息队列
//添加消息：先获取队列或直接凭ID添加
//获取消息：获取队列，自行制定读取规则
template <typename T>
class MsgManager {
 public:
  static MsgManager& GetInstance() {
    static MsgManager instance;
    return instance;
  }
  MsgManager(const MsgManager&) = delete;
  MsgManager& operator=(const MsgManager&) = delete;
  ~MsgManager();

  bool AddMsg(const std::string& id, const T& msg);
  void AddLastMsg(const std::string& id, const T& msg);

  void Remove(const std::string& id, bool _now = true);

  void Clear();
  void Close();

  void SetInterval(uint32_t m_recycleInterval);

  std::shared_ptr<CBlockQueue<T>>& AddQueue(const std::string& id);
  void AddQueue(const std::string& id,
                const std::shared_ptr<CBlockQueue<T>>& ptrQueue);
  bool GetQueue(const std::string& id,
                std::shared_ptr<CBlockQueue<T>>& ptrQueue);

 private:
  MsgManager();
  void Recycle();

  std::atomic<bool> m_isClose;
  uint32_t m_recycleInterval;  //回收间隔，毫秒

  std::thread m_recycleThread;              //回收过期的进度信息
  std::condition_variable m_noEmptyQueue;   //队列非空
  std::condition_variable m_noEmptyDumped;  //垃圾队列非空
  std::mutex m_mtxQueue, m_mtxRecycle;

  std::queue<std::string> m_dumpedIDs;  //垃圾队列id
  //有序map，方便获取最后添加的队列
  std::map<std::string, std::shared_ptr<CBlockQueue<T>>> m_idProgressQueue;
};

template <typename T>
MsgManager<T>::MsgManager() : m_isClose(false), m_recycleInterval(2000) {
  //构造时开启守护线程
  std::thread _recycle(&MsgManager::Recycle, this);
  m_recycleThread.swap(_recycle);
}

template <typename T>
MsgManager<T>::~MsgManager() {
  Close();
  if (m_recycleThread.joinable()) m_recycleThread.join();
}

/**
 * @brief 添加消息
 *
 * @param id 队列id
 * @param msg 消息
 */
template <typename T>
bool MsgManager<T>::AddMsg(const std::string& id, const T& msg) {
  std::lock_guard<std::mutex> locker(m_mtxQueue);
  if (m_idProgressQueue.find(id) == m_idProgressQueue.end()) return false;
  m_idProgressQueue[id]->Push(msg);
  return true;
}

//添加最后一条消息，一定时间后队列自动清除
template <typename T>
void MsgManager<T>::AddLastMsg(const std::string& id, const T& msg) {
  if (!AddMsg(id, msg)) return;
  {
    std::lock_guard<std::mutex> locker(m_mtxRecycle);
    m_dumpedIDs.push(id);
  }
  m_noEmptyDumped.notify_one();
}

/**
 * @brief (延时)移除消息队列
 *
 * @param id 队列ID
 * @param _now 立即移除？
 */
template <typename T>
void MsgManager<T>::Remove(const std::string& id, bool _now) {
  if (_now) {
    std::lock_guard<std::mutex> locker(m_mtxQueue);
    m_idProgressQueue.erase(id);
    return;
  }
  {
    std::lock_guard<std::mutex> locker(m_mtxRecycle);
    m_dumpedIDs.push(id);
  }
  m_noEmptyDumped.notify_one();
}

template <typename T>
void MsgManager<T>::Clear() {
  std::lock_guard<std::mutex> locker(m_mtxQueue);
  m_idProgressQueue.clear();
}

template <typename T>
void MsgManager<T>::Close() {
  {
    std::lock_guard<std::mutex> locker(m_mtxQueue);
    Clear();
    m_isClose = true;
  }
  //唤醒守护线程
  m_noEmptyDumped.notify_one();
}

template <typename T>
void MsgManager<T>::SetInterval(uint32_t _recycleInterval) {
  if (100 > _recycleInterval || 100000 < _recycleInterval) return;
  m_recycleInterval = _recycleInterval;
}

template <typename T>
std::shared_ptr<CBlockQueue<T>>& MsgManager<T>::AddQueue(
    const std::string& id) {
  std::lock_guard<std::mutex> locker(m_mtxQueue);
  m_idProgressQueue[id] = std::make_shared<CBlockQueue<T>>();
  m_noEmptyQueue.notify_all();
  return m_idProgressQueue[id];
}

template <typename T>
void MsgManager<T>::AddQueue(const std::string& id,
                             const std::shared_ptr<CBlockQueue<T>>& ptrQueue) {
  std::lock_guard<std::mutex> locker(m_mtxQueue);
  m_idProgressQueue[id] = ptrQueue;
  m_noEmptyQueue.notify_all();
}

//尝试获取一个消息队列，等待超时也找不到id时，返回false
template <typename T>
bool MsgManager<T>::GetQueue(const std::string& id,
                             std::shared_ptr<CBlockQueue<T>>& ptrQueue) {
  std::unique_lock<std::mutex> locker(m_mtxQueue);
  auto it = m_idProgressQueue.find(id);
  if (it == m_idProgressQueue.end()) {
    m_noEmptyQueue.wait_for(locker,
                            std::chrono::milliseconds(m_recycleInterval));
    if (m_isClose) return false;
    it = m_idProgressQueue.find(id);
    if (it == m_idProgressQueue.end()) return false;
  }
  ptrQueue = it->second;
  return true;
}

//实现效果：dumpIDs中添加垃圾后，延迟删除
//每隔recycleInterval清空一次dumpedIDs。如果dumpedIDs为空，阻塞直到下一次唤醒
template <typename T>
void MsgManager<T>::Recycle() {
  pthread_setname_np(pthread_self(), "msg_recycle");
  while (!m_isClose) {
    std::unique_lock<std::mutex> locker(m_mtxRecycle);
    while (m_dumpedIDs.empty()) {
      m_noEmptyDumped.wait(locker);
      if (m_isClose) return;
    }
    locker.unlock();
    auto dumpedNum = m_dumpedIDs.size();
    std::this_thread::sleep_for(std::chrono::milliseconds(m_recycleInterval));
    if (m_isClose) return;
    locker.lock();
    //如果在删除前有新增，等待下一轮清除
    if (dumpedNum < m_dumpedIDs.size()) continue;
    std::lock_guard<std::mutex> queueLocker(m_mtxQueue);
    while (!m_dumpedIDs.empty()) {
      m_idProgressQueue.erase(m_dumpedIDs.front());
      m_dumpedIDs.pop();
    }
  }
}
}  // namespace util
}  // namespace xbrother
