#include "nats_client.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <thread>

using namespace std;

namespace xbrother {
namespace xboard {
void msleep(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// new begin
NatsClient::NatsClient(std::shared_ptr<TNorthOption> option) : m_option(option), m_natsOpt(nullptr) {
  m_run = false;
  m_url = m_option->sIp + ":" + std::to_string(m_option->port);
  m_subject = "";  // topic写死
}

bool NatsClient::Init() {
  std::cout << "NatsClient::Init" << std::endl;
  natsStatus s = NATS_OK;

  s = natsOptions_Create(&m_natsOpt);
  if (s == NATS_OK) {
    s == natsOptions_SetPingInterval(m_natsOpt, 20000);  //设置心跳间隔为2s
  } else {
    return false;
  }

  if (s == NATS_OK) {
    s == natsOptions_SetMaxPingsOut(m_natsOpt, 5);  //设置心跳失败重试次数为5次
  } else {
    return false;
  }

  if (s == NATS_OK) {
    s == natsOptions_SetMaxReconnect(m_natsOpt, -1);  //设置重连次数为无限次
  } else {
    return false;
  }

  if (s == NATS_OK) {
    s == natsOptions_SetRetryOnFailedConnect(m_natsOpt, true, nullptr, nullptr);  //设置初始连接失败后依旧继续尝试连接
  } else {
    return false;
  }

  if (s == NATS_OK) {
    s == natsOptions_SetURL(m_natsOpt, m_url.c_str());  //设置server URL
  } else {
    return false;
  }
  return true;
}

bool NatsClient::Connect() {
  std::cout << "Connect" << std::endl;
  natsStatus status = natsConnection_Connect(&m_natsConnect, m_natsOpt);
  if (status != NATS_OK) {
    return false;
  }
  return true;
}

bool NatsClient::DisConnect() {
  std::cout << "NatsClient::DisConnect" << std::endl;
  lock_guard<mutex> lock(m_mutex);
  natsConnection_Destroy(m_natsConnect);
  nats_Close();
}

void NatsClient::Start() {
  std::cout << "MqttClient::Start" << std::endl;
  // Info("{}", __FUNCTION__);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_run = true;
    //运行
    m_threadRun = thread(&NatsClient::Run, this);
    m_threadRun.detach();
  }
}

void NatsClient::Stop() {
  std::cout << "NatsClient::Stop" << std::endl;
  std::lock_guard<std::mutex> lock(m_mutex);
  if (!m_run) {
    m_run = false;
    DisConnect();
  }
}

void NatsClient::Run() {
  while (m_run) {
    ProccessSpotValue();
    msleep(10);
  }
}

void NatsClient::PushValue(const std::string &spotvalue, const std::string &resource_id, int status, int time) {
  if ((natsConnection_Status(m_natsConnect) == NATS_CONN_STATUS_CONNECTED) || natsConnection_IsDraining(m_natsConnect)) {
    lock_guard<std::mutex> lock(m_mutex);
    m_dataList.emplace_back(spotvalue);
  } else {
    std::cout << "natsConnection_Status or  natsConnection_IsDraining error" << std::endl;
  }
}

void NatsClient::ProccessSpotValue() {
  // std::cout<<"---------------processData"<<std::endl;
  if (!((natsConnection_Status(m_natsConnect) == NATS_CONN_STATUS_CONNECTED) || natsConnection_IsDraining(m_natsConnect))) {
    if (m_dataList.size() > 100) {
      // Errorf("nats not connect, data list > 100, clear it");
      std::cout << "data list > 100" << std::endl;
      m_dataList.clear();
    }
    return;
  }
  string data = "";
  {
    lock_guard<std::mutex> lock(m_mutex);
    data = m_dataList.front();
    m_dataList.pop_front();
  }
  try {
    lock_guard<std::mutex> lock(m_mutex);
    int dataLen = data.size();
    auto retStatus = natsConnection_Publish(m_natsConnect, m_subject.c_str(), data.c_str(), dataLen);
    ++m_pubCount;
    if (m_pubCount % 50 == 0) {
      std::cout << "natsConnection_Publish, m_subject:" << m_subject << " retStatus:" << (int)retStatus << " pubCount:" << m_pubCount << std::endl;
    }
    // Infof("address: %s", m_subject.c_str());
  } catch (exception &e) {
    m_dataList.clear();
  }
}

// new end
NatsClient::~NatsClient() { Stop(); }
}  // namespace xboard
}  // namespace xbrother