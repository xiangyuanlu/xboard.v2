//管理来自cmdb的device、spot等资源
// TODO提供单独的app供其他APP调用
#pragma once
#include <list>
#include <memory>
#include <mutex>

#include "IResource_observer.h"
// #include "xshm.h"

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
  //一般不允许主动获取resource
  inline nlohmann::json& GetResource() { return m_resource; }

  void Attach(std::shared_ptr<IResourceObserver> observer);
  void Detach(std::shared_ptr<IResourceObserver> observer);
  ~SharedResourceManager();

 private:
  SharedResourceManager();

  bool UpdateAll(const std::string& flag);
  bool NotifyCMDB(const std::string& flag);
  void NotifyObserver(const std::string& flag);

  bool m_close;
  std::mutex m_mutex;  //控制更新resource的请求
  std::list<std::shared_ptr<IResourceObserver>> m_observers;  //观察者列表
  nlohmann::json m_resource;  //设备测点资源缓存
  // IShm* m_xwebShm;     //与xweb共享的内存，由cmdb添加
};

class SharedResourceConfig {
 public:
  constexpr static const char* cmdb_resource_url =
      "http://127.0.0.1:80/xcmdb.Cmdb/resources/all";
  // "http://192.168.55.242:80/xcmdb.Cmdb/resources/all";
};

}  // namespace xboard
}  // namespace xbrother