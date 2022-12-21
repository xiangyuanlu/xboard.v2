#include "shared_resource_manager.h"

#include <cinatra.hpp>

#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

SharedResourceManager::SharedResourceManager() {
  m_close = false;
  m_upToDate = false;
}

SharedResourceManager::~SharedResourceManager() {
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
bool SharedResourceManager::UpdateResource(const std::string& flag,
                                           bool async) {
  if (async) {
    std::thread update_thread(&SharedResourceManager::UpdateAll, this, flag);
    update_thread.detach();
    return true;
  } else {
    return UpdateAll(flag);
  }
}

//订阅者主动获取最新的资源。如果不是最新的，调cmdb接口更新
// PS:如果更新失败，最后结果可能仍然不是最新的,可以根据m_upToDate判断
const nlohmann::json& SharedResourceManager::GetResource() {
  if (!m_upToDate) m_upToDate = NotifyCMDB("SharedResourceManager");
  return m_resource;
}

void SharedResourceManager::SetOverDue() {
  m_upToDate = false;
  NotifyObserverOverDue();
}

void SharedResourceManager::Attach(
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

void SharedResourceManager::Detach(
    const std::shared_ptr<IResourceObserver>& observer) {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  m_observers.remove(observer);
}

//主动全量更新并通知观察者
bool SharedResourceManager::UpdateAll(const std::string& flag) {
  m_upToDate = NotifyCMDB(flag);
  if (m_upToDate) NotifyObserverUpdate(flag);
  return m_upToDate;
}

//通过cmdb更新全量资源
bool SharedResourceManager::NotifyCMDB(const std::string& flag) {
  nlohmann::json reqObj;
  reqObj["version"] = 0;
  reqObj["type"] = "sync";
  reqObj["token"] = flag;
  auto reqStr = reqObj.dump();

  Info("SharedResourceManager NotifyPushResource request:{}", reqStr);
  auto cli = cinatra::client_factory::instance().new_client();
  cinatra::response_data resp =
      cli->post(SharedResourceConfig::cmdb_resource_url, reqStr,
                SharedResourceConfig::time_out);

  if (resp.status == 200) {
    Info("SharedResourceManager NotifyPushResource success, token: {}", flag);
    std::lock_guard<std::mutex> lock(m_mtxResource);
    if (resp.resp_body.size() < 10) {
      Info("SharedResourceManager get empty resource!");
      m_resource.clear();
    } else {
      try {
        m_resource = std::move(nlohmann::json::parse(resp.resp_body));
      } catch (const std::exception& e) {
        Error("SharedResourceManager parse resource result error:{}", e.what());
        return false;
      }
    }
    return true;
  }
  Error("SharedResourceManager update resource failed, status: {}",
        resp.status);
  return false;
}

//通知观察者更新
void SharedResourceManager::NotifyObserverUpdate(const std::string& flag) {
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
void SharedResourceManager::NotifyObserverOverDue() {
  std::lock_guard<std::shared_mutex> lock(m_mtxObserver);
  for (const auto& observer : m_observers) {
    if (observer != nullptr)
      observer->OnOverDue();
    else
      //应该手动移除，这里不应该出现，可能有问题
      m_observers.remove(observer);
  }
}

}  // namespace xboard
}  // namespace xbrother
