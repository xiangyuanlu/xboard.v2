
#pragma once
#include <memory>
#include <shared_mutex>
#include <thread>
#include <vector>

#include "IResource_subscriber.h"
#include "pkg/util/c_block_queue.h"
#include "resource_publisher.h"
namespace xbrother {
namespace resource {

enum SHREventType {
  Update = 1,  //包含添加和更新设备
  Delete,      //删除设备，也包含因删除点表导致的设备删除
  Template     //更新使用中的点表
};

struct SHREvent {
  SHREventType _type;
  std::shared_ptr<void> _data;
  SHREvent() {
    _type = SHREventType::Update;
    _data = nullptr;
  }
  SHREvent(SHREventType _type, std::shared_ptr<void> _data)
      : _type(_type), _data(_data) {}
};

class ResourcePublisher;
//来自cmdb的device、spot等资源的订阅发布中心
class SHRCenter {
  friend class ResourcePublisher;

 public:
  static SHRCenter& GetInstance() {
    static SHRCenter instance;
    return instance;
  }
  SHRCenter(const SHRCenter&) = delete;
  SHRCenter& operator=(const SHRCenter&) = delete;
  ~SHRCenter();

  inline const bool IsUpToDate() { return m_upToDate; }
  inline const nlohmann::json& GetResource() { return m_resource; }
  bool UpdateResource(bool violently = false);

  void Attach(const std::shared_ptr<IResourceSubscriber>& subscriber);
  void Detach(const std::shared_ptr<IResourceSubscriber>& subscriber);

 protected:
  void AddSHREvent(const SHREvent& shrEvent);

 private:
  void ProcessSHREvent();
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids);
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources);
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs);

  SHRCenter();

  std::atomic<bool> m_close;     //已关闭？
  std::atomic<bool> m_upToDate;  //缓存最新？
  std::mutex m_mtxResource;
  std::shared_mutex m_mtxSubscriber;
  std::thread m_processThread;
  std::vector<std::weak_ptr<IResourceSubscriber>> m_subscribers;  //订阅者列表
  util::CBlockQueue<SHREvent> m_shrEventQueue;  //事件队列，原子性 阻塞消费
  nlohmann::json m_resource;                    //设备测点资源缓存
  std::string cmdb_resource_url;
};

class SharedResourceConfig {
 public:
  constexpr static const char* cmdb_resource_url =
#if defined(__x86_64)
      "http://127.0.0.1:8080/xcmdb.Cmdb/resources/all";
#else
      "http://127.0.0.1:80/xcmdb.Cmdb/resources/all";
#endif
  static const size_t time_out = 50;
};

}  // namespace resource
}  // namespace xbrother