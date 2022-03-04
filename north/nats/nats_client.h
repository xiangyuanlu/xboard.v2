#pragma once

#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "nats/src/nats.h"
//#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

class NatsClient {
  public:
  bool push(const std::string& pubData);
  bool init(const std::string& url, const std::string& subject);

  void processData();
  ~NatsClient();
  NatsClient();

  private:
  bool initNats();
  void initEventBase();

  bool conn();
  void disconnect();

  std::mutex mutex_;
  std::string m_url;
  std::string m_subject;
  std::list<std::string> m_dataList;
  std::recursive_mutex lock_;
  bool m_Run;
  int m_pubCount;

  public:
  natsConnection* conn_;
};

}  // namespace xboard

}  // namespace xbrother
