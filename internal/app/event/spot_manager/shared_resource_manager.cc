#include "shared_resource_manager.h"

#include <cinatra.hpp>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
//#include "third_path/rapidjson-1.1.0/include/rapidjson/document.h"
//#include "third_path/rapidjson-1.1.0/include/rapidjson/prettywriter.h"
#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
namespace xbrother {
namespace xboard {

SharedResourceManager::SharedResourceManager() {}
SharedResourceManager::~SharedResourceManager() {}

void SharedResourceManager::UpdateResource(bool async) {
  std::lock_guard<std::mutex> lock(m_mutex);
  if (async) {
    std::thread update_thread(&SharedResourceManager::NotifyPushResource, this);
    update_thread.detach();
  } else {
    NotifyPushResource();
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

void SharedResourceManager::Notify() {
  for (auto observer : m_observers) {
    if (observer != nullptr) observer->OnUpdate(m_resource);
  }
}

void SharedResourceManager::NotifyPushResource() {
  rapidjson::Document objReq;
  objReq.SetObject();
  rapidjson::Document::AllocatorType& allocator = objReq.GetAllocator();
  objReq.AddMember("version", 0, allocator);
  //同步方式获取resource，则通过接口返回/异步则会写入共享内存
  objReq.AddMember("type", "sync", allocator);
  objReq.AddMember("token", "SharedResource", allocator);

  rapidjson::StringBuffer sb;
  rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
  objReq.Accept(writer);
  std::string objReqStr = sb.GetString();

  Info("NotifyPushResource request:{}", objReqStr.c_str());
  auto cli = cinatra::client_factory::instance().new_client();
  cinatra::response_data resp =
      cli->post(SharedResourceConfig::cmdb_resource_url, objReqStr);

  if (resp.status != 200) {
    Error("client.POST failed, status:{}", resp.status);
  } else {
    //成功更新resource后，通知观察者更新
    m_resource = resp.resp_body.data();
    Notify();
    // Info("NotifyPushResource success recv:{}", m_resource.c_str());
  }
}
}  // namespace xboard
}  // namespace xbrother
