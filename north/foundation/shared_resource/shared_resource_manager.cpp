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
 * @brief 主动通知目标更新资源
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

//主动获取最新的资源。如果不是最新的，调cmdb接口更新
// PS:如果更新失败，最后结果可能仍然不是最新的,可以根据m_upToDate判断
const nlohmann::json& SharedResourceManager::GetResource() {
  if (!m_upToDate) m_upToDate = NotifyCMDB("SharedResourceManager");
  const nlohmann::json& res = m_resource;
  return res;
}

void SharedResourceManager::Attach(
    std::shared_ptr<IResourceObserver> observer) {
  //避免重复添加
  for (const auto& m_observer : m_observers) {
    if (m_observer == observer) {
      return;
    }
  }
  m_observers.emplace_back(observer);
}

void SharedResourceManager::Detach(
    std::shared_ptr<IResourceObserver> observer) {
  m_observers.remove(observer);
}

//主动全量更新并通知观察者
bool SharedResourceManager::UpdateAll(const std::string& flag) {
  m_upToDate = NotifyCMDB(flag);
  if (m_upToDate) NotifyObserver(flag);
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
  int retry = 0;
  while (!m_close && retry < 3) {
    cinatra::response_data resp =
        cli->post(SharedResourceConfig::cmdb_resource_url, reqStr,
                  SharedResourceConfig::time_out);

    if (resp.status == 200) {
      Info("SharedResourceManager NotifyPushResource success, token: {}", flag);
      //成功更新resource后，通知观察者更新
      std::lock_guard<std::mutex> lock(m_mutex);
      if (resp.resp_body.size() < 10) {
        Info("SharedResourceManager get empty resource!");
        m_resource.clear();
      } else {
        try {
          m_resource = nlohmann::json::parse(resp.resp_body);
        } catch (const std::exception& e) {
          Error("SharedResourceManager parse resource result error:{}",
                e.what());
          return false;
        }
      }
      return true;
    }
    retry++;
    Error(
        "SharedResourceManager get resource from cmdb post failed, status:{}, "
        "retry {}/3",
        resp.status, retry);
  }
  Error("SharedResourceManager give up get resource after 3 failure");
  return false;
}

//通知观察者更新
void SharedResourceManager::NotifyObserver(const std::string& flag) {
  for (const auto& observer : m_observers) {
    if (observer != nullptr)
      observer->OnUpdate(m_resource, flag);
    else
      //不应该出现
      m_observers.remove(observer);
  }
}

}  // namespace xboard
}  // namespace xbrother
