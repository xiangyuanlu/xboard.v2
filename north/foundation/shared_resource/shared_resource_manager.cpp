#include "shared_resource_manager.h"

#include <cinatra.hpp>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"

namespace xbrother {
namespace xboard {

SharedResourceManager::SharedResourceManager() {}
SharedResourceManager::~SharedResourceManager() {}

/**
 * @brief 主动通知目标更新资源
 *
 * @param flag 标志位，调用者自行确定以对更新结果作不同处理
 * @param async 异步更新？true时开启线程去更新
 * @return
 * 异步时总是返回true;同步时将会阻塞,返回接口是否调用成功
 * 应当认为只有false有意义
 */
bool SharedResourceManager::UpdateResource(const std::string& flag,
                                           bool async) {
  if (async) {
    std::thread update_thread(&SharedResourceManager::NotifyPushResource, this,
                              flag);
    update_thread.detach();
    return true;
  } else {
    return NotifyPushResource(flag);
  }
}

void SharedResourceManager::Attach(
    std::shared_ptr<IResourceObserver> observer) {
  //避免重复添加
  for (auto m_observer : m_observers) {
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

void SharedResourceManager::Notify(const std::string& flag) {
  for (auto observer : m_observers) {
    if (observer != nullptr) observer->OnUpdate(m_resource, flag);
  }
}

bool SharedResourceManager::NotifyPushResource(const std::string& flag) {
  rapidjson::Document objReq;
  objReq.SetObject();
  rapidjson::Document::AllocatorType& allocator = objReq.GetAllocator();
  objReq.AddMember("version", 0, allocator);
  //同步方式获取resource，则通过接口返回/异步则会写入共享内存
  objReq.AddMember("type", "sync", allocator);
  rapidjson::Value real_value(rapidjson::kStringType);
  real_value.SetString(flag.c_str(), flag.size());
  objReq.AddMember("token", real_value, allocator);

  rapidjson::StringBuffer sb;
  rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
  objReq.Accept(writer);
  std::string objReqStr = sb.GetString();

  Info("SharedResourceManager NotifyPushResource request:{}",
       objReqStr.c_str());
  auto cli = cinatra::client_factory::instance().new_client();
  cinatra::response_data resp =
      cli->post(SharedResourceConfig::cmdb_resource_url, objReqStr);

  if (resp.status != 200) {
    Error("client.POST failed, status:{}", resp.status);
    return false;
  }
  Info("SharedResourceManager NotifyPushResource success");
  //成功更新resource后，通知观察者更新
  m_mutex.lock();
  m_resource = std::string(resp.resp_body.data(), resp.resp_body.size());
  m_mutex.unlock();
  Notify(flag);
  return true;
}
}  // namespace xboard
}  // namespace xbrother
