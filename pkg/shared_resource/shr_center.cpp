#include "shr_center.h"

#include <cinatra.hpp>

#include "pkg/util/log/log.h"

namespace xbrother {
namespace resource {

SHRCenter::SHRCenter() : m_close(false), m_upToDate(false) {
  std::thread _progress(&SHRCenter::ProcessSHREvent, this);
  m_processThread.swap(_progress);

  const char* fileName = "/xbrother/app/xweb/config/global/config.json";
  std::string webPort;
  if (access(fileName, F_OK) == 0) {
    std::ifstream file(fileName);
    if (file.is_open()) {
      nlohmann::json data;
      try {
        file >> data;
        auto& server_json = data.at("server");
        uint32_t webPortInt = server_json.at("port").get<uint32_t>();
        if (webPortInt < 0 || webPortInt > 65535) {
          Error("read xweb global config port is illegeal {}, set port 80",
                webPortInt);
          webPortInt = 80;
        }
        webPort = std::to_string(webPortInt);
        Info("read xweb server port {}", webPort);
      } catch (...) {
        Error("read xweb global config catchs exp, set port 80");
        webPort = "80";
      }
    } else {
      Error("open xweb global config error, set port 80");
      webPort = "80";
    }
  } else {
    Error("there is no xweb global config, set port 80");
    webPort = "80";
  }
  cmdb_resource_url = "http://127.0.0.1:" + webPort + "/xcmdb.Cmdb/resources/all";
}

SHRCenter::~SHRCenter() {
  m_close = true;
  m_subscribers.clear();
  if (m_processThread.joinable()) m_processThread.join();
}

/**
 * @brief 主动暴露更新资源的接口，方便调cmdb接口失败时订阅者作出相应反应
 *
 * @param violently 强制调接口更新，默认false
 * @return true 当接口调用成功且解析json成功时
 */
bool SHRCenter::UpdateResource(bool violently) {
  if (m_upToDate && !violently) {
    Info("SHRCenter already update to date, no request sent");
    return true;
  }
  // TODO:使用SharedResourceConfig::time_out编译不过
  Info("SHRCenter send UpdateResource request with time out: 50s");
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> _{nullptr, [&](auto&&) { cli->close(); }};
  cinatra::response_data resp = cli->get(cmdb_resource_url, SharedResourceConfig::time_out);

  if (resp.status == 200) {
    Info("SHRCenter UpdateResource success");
    OpDebug("SHRCenter receive response: {}", resp.resp_body);
    std::lock_guard<std::mutex> lock(m_mtxResource);
    if (resp.resp_body.size() < 10) {
      Info("SHRCenter get empty resource!");
      m_resource.clear();
    } else {
      try {
        m_resource = std::move(nlohmann::json::parse(resp.resp_body));
      } catch (const std::exception& e) {
        Error("SHRCenter parse resource error:{}", e.what());
        return false;
      }
    }
    m_upToDate = true;
    return true;
  }
  Error("SHRCenter update resource request failed, status: {}", resp.status);
  return false;
}

//可以使用指定订阅某个资源事件的方式，但没必要，只有有限个事件，直接通知全部事件
void SHRCenter::Attach(const std::shared_ptr<IResourceSubscriber>& subscriber) {
  std::lock_guard<std::shared_mutex> lock(m_mtxSubscriber);
  //避免重复添加
  for (const auto& _subscriber : m_subscribers) {
    if (_subscriber.lock() == subscriber) {
      return;
    }
  }
  m_subscribers.emplace_back(std::weak_ptr<IResourceSubscriber>(subscriber));
}

void SHRCenter::Detach(const std::shared_ptr<IResourceSubscriber>& subscriber) {
  std::lock_guard<std::shared_mutex> lock(m_mtxSubscriber);
  for (auto it = m_subscribers.begin(); it != m_subscribers.end(); it++) {
    if (it->lock() == subscriber) {
      m_subscribers.erase(it);
      return;
    }
  }
}

void SHRCenter::AddSHREvent(const SHREvent& shrEvent) { m_shrEventQueue.Push(shrEvent); }

void SHRCenter::ProcessSHREvent() {
  pthread_setname_np(pthread_self(), "shr_process");
  //空闲时的等待周期取决于pop delay
  m_shrEventQueue.SetDelay(5000);
  Info("SHRCenter start ProcessSHREvent with wait time out: 5s");
  while (!m_close) {
    SHREvent shrEvent;
    if (m_shrEventQueue.Pop(shrEvent)) {
      m_upToDate = false;
      switch (shrEvent._type) {
        case SHREventType::Delete:
          OnDevicesDeleted(std::static_pointer_cast<ResourceIDs>(shrEvent._data));
          break;
        case SHREventType::Update:
          OnDevicesUpdate(std::static_pointer_cast<nlohmann::json>(shrEvent._data));
          break;
        case SHREventType::Template:
          OnTemplatesUpdate(std::static_pointer_cast<TemplateIDs>(shrEvent._data));
          break;
        default:
          Error("SHRCenter: unknown resource event type: {}", shrEvent._type);
          break;
      }
    }
  }
}

void SHRCenter::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  OpDebug("SHRCenter delete devices processing");
  std::lock_guard<std::shared_mutex> lock(m_mtxSubscriber);
  std::shared_ptr<IResourceSubscriber> subscriber;
  for (auto it = m_subscribers.begin(); it != m_subscribers.end(); it++) {
    subscriber = it->lock();
    if (subscriber.use_count() > 0) {
      subscriber->OnDevicesDeleted(resource_ids);
    } else {
      //异常置空，删除并提示
      Error("SHRCenter remove a null subscriber");
      m_subscribers.erase(it);
    }
  }
}

void SHRCenter::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {
  OpDebug("SHRCenter update devices processing");
  std::lock_guard<std::shared_mutex> lock(m_mtxSubscriber);
  std::shared_ptr<IResourceSubscriber> subscriber;
  for (auto it = m_subscribers.begin(); it != m_subscribers.end(); it++) {
    subscriber = it->lock();
    if (subscriber.use_count() > 0) {
      subscriber->OnDevicesUpdate(resources);
    } else {
      //异常置空，删除并提示
      Error("SHRCenter remove a null subscriber");
      m_subscribers.erase(it);
    }
  }
}

void SHRCenter::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {
  OpDebug("SHRCenter update template processing");
  std::lock_guard<std::shared_mutex> lock(m_mtxSubscriber);
  std::shared_ptr<IResourceSubscriber> subscriber;
  for (auto it = m_subscribers.begin(); it != m_subscribers.end(); it++) {
    subscriber = it->lock();
    if (subscriber.use_count() > 0) {
      subscriber->OnTemplatesUpdate(templateIDs);
    } else {
      //异常置空，删除并提示
      Error("SHRCenter remove a null subscriber");
      m_subscribers.erase(it);
    }
  }
}

}  // namespace resource
}  // namespace xbrother
