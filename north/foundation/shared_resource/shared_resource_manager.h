//管理来自cmdb的device、spot等资源
// TODO使用配置管理共享内存文件、接口地址等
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
  //启动线程更新资源
  void UpdateResource();
  //一般不允许主动获取resource
  inline std::string getResource() { return m_resource; }
  void attach(std::shared_ptr<IResourceObserver> observer);
  void detach(std::shared_ptr<IResourceObserver> observer);
  ~SharedResourceManager();

 private:
  SharedResourceManager();
  //通过cmdb更新数据（TODO更新到共享内存
  void notifyPushResource();
  //通知观察者更新
  void notify();

  std::mutex m_mutex;  //控制更新resource的请求
  std::list<std::shared_ptr<IResourceObserver>> m_observers;  //观察者列表
  std::string m_resource;  //设备测点资源缓存
  // IShm* m_xwebShm;     //与xweb共享的内存，由cmdb添加
};

class SharedResourceConfig {
 public:
  constexpr static const char* cmdb_resource_url =
      "http://192.168.55.242:80/xcmdb.Cmdb/ListGetLocalResources";
  //配合cmdb接口唯一标识snmp北向
  constexpr static const char* snmp_token = "snmp_token";
};

}  // namespace xboard
}  // namespace xbrother