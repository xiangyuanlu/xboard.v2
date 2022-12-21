//管理来自cmdb的device、spot等资源
// TODO提供单独的app供其他APP调用
#pragma once
#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <shared_mutex>

#include "IResource_observer.h"

namespace xbrother {
namespace xboard {
class SharedResourceManager {
 public:
  static SharedResourceManager& GetInstance() {
    static SharedResourceManager instance;
    return instance;
  }
  SharedResourceManager(const SharedResourceManager&) = delete;
  SharedResourceManager& operator=(const SharedResourceManager&) = delete;

  bool UpdateResource(const std::string& flag, bool async = true);
  const nlohmann::json& GetResource();

  inline bool IsUpToDate() { return m_upToDate; }
  void SetOverDue();

  void Attach(const std::shared_ptr<IResourceObserver>& observer);
  void Detach(const std::shared_ptr<IResourceObserver>& observer);
  ~SharedResourceManager();

 private:
  SharedResourceManager();

  bool UpdateAll(const std::string& flag);
  bool NotifyCMDB(const std::string& flag);
  void NotifyObserverUpdate(const std::string& flag);
  void NotifyObserverOverDue();

  std::atomic<bool> m_close;     //已关闭？
  std::atomic<bool> m_upToDate;  //最新？

  std::mutex m_mtxResource;
  std::shared_mutex m_mtxObserver;
  std::list<std::shared_ptr<IResourceObserver>> m_observers;  //观察者列表
  nlohmann::json m_resource;  //设备测点资源缓存
};

class SharedResourceConfig {
 public:
  constexpr static const char* cmdb_resource_url =
#if defined(__x86_64)
      "http://127.0.0.1:8080/xcmdb.Cmdb/resources/all";
#else
      "http://127.0.0.1:80/xcmdb.Cmdb/resources/all";
#endif
  static const size_t time_out = 5;
};

}  // namespace xboard
}  // namespace xbrother