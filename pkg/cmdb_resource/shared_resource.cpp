#include "shared_resource.h"

#include <cinatra.hpp>

#include "pkg/util/log/log.h"

namespace xbrother {
namespace resource {

SharedResource::SharedResource() {
  m_close = false;
  m_upToDate = false;
}

SharedResource::~SharedResource() {
  m_close = true;
  m_observers.clear();
}

/**
 * @brief 主动通知目标更新资源,订阅者不应主动调用，而是由发布者调用
 *
 * @param flag 标志位，调用者自行确定以对更新结果作不同处理
 * @param async 异步更新？true时开启线程去更新
 * @return
 * 异步时总是返回true;同步时将会等待,返回接口是否调用并成功解析返回值
 * 应当认为只有false有意义
 */
bool SharedResource::UpdateResource(const std::string& flag, bool async) {
  if (async) {
    std::thread update_thread(&SharedResource::UpdateAll, this, flag);
    update_thread.detach();
    return true;
  } else {
    return UpdateAll(flag);
  }
}

//订阅者主动获取最新的资源。如果不是最新的，调cmdb接口更新
// PS:如果更新失败，最后结果可能仍然不是最新的,可以根据m_upToDate判断
const nlohmann::json& SharedResource::GetResource() {
  if (!m_upToDate) m_upToDate = NotifyCMDB("SharedResource");
  return m_resource;
}

void SharedResource::SetOverDue() {
  m_upToDate = false;
  NotifyObserverOverDue();
}

void SharedResource::Attach(
    const std::shared_ptr<IResourceObserver>& observer) {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  //避免重复添加
  for (const auto& m_observer : m_observers) {
    if (m_observer == observer) {
      return;
    }
  }
  m_observers.emplace_back(observer);
}

void SharedResource::Detach(
    const std::shared_ptr<IResourceObserver>& observer) {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  m_observers.remove(observer);
}

//主动全量更新并通知观察者
bool SharedResource::UpdateAll(const std::string& flag) {
  m_upToDate = NotifyCMDB(flag);
  if (m_upToDate) NotifyObserverUpdate(flag);
  return m_upToDate;
}

//通过cmdb更新全量资源
bool SharedResource::NotifyCMDB(const std::string& flag) {
  nlohmann::json reqObj;
  reqObj["version"] = 0;
  reqObj["type"] = "sync";
  reqObj["token"] = flag;
  auto reqStr = reqObj.dump();

  Info("SharedResource NotifyPushResource request:{}", reqStr);
  auto cli = cinatra::client_factory::instance().new_client();
  cinatra::response_data resp =
      cli->post(SharedResourceConfig::cmdb_resource_url, reqStr,
                SharedResourceConfig::time_out);

  if (resp.status == 200) {
    Info("SharedResource NotifyPushResource success, token: {}", flag);
    std::lock_guard<std::mutex> lock(m_mtxResource);
    if (resp.resp_body.size() < 10) {
      Info("SharedResource get empty resource!");
      m_resource.clear();
    } else {
      try {
        m_resource = std::move(nlohmann::json::parse(resp.resp_body));
      } catch (const std::exception& e) {
        Error("SharedResource parse resource result error:{}", e.what());
        return false;
      }
    }
    return true;
  }
  Error("SharedResource update resource failed, status: {}", resp.status);
  return false;
}

//通知观察者更新
void SharedResource::NotifyObserverUpdate(const std::string& flag) {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  for (const auto& observer : m_observers) {
    if (observer != nullptr)
      observer->OnUpdate(m_resource, flag);
    else
      //应该手动移除，这里不应该出现，可能有问题
      m_observers.remove(observer);
  }
}

//通知观察者过期
void SharedResource::NotifyObserverOverDue() {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  for (const auto& observer : m_observers) {
    if (observer != nullptr)
      observer->OnOverDue();
    else
      //应该手动移除，这里不应该出现，可能有问题
      m_observers.remove(observer);
  }
}

}  // namespace resource
}  // namespace xbrother
