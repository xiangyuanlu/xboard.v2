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

// push data from xboard to datalist
bool NatsClient::push(const std::string &pubData) {
  if ((natsConnection_Status(conn_) == NATS_CONN_STATUS_CONNECTED) || natsConnection_IsDraining(conn_)) {
    if (natsConnection_Publish(conn_, m_subject.c_str(), pubData.c_str(), pubData.size()) == 0) {
      ++m_pubCount;
      if (m_pubCount % 50 == 0) {
        std::cout << "natsConnection_Publish, m_subject:" << m_subject << " pubCount:" << m_pubCount << std::endl;
      }
      return true;
    } else {
      std::cout << "natsConnection_Publish failed" << std::endl;
    }
  }
  std::cout<<"connect error"<<std::endl;
  return false;
}

bool NatsClient::init(const std::string &url, const std::string &subject) {
  try {
    m_url = url;
    m_subject = subject;
    // Infof("%s init nats(url:%s subject:%s)", __FUNCTION__, url, subject);
    return initNats();
  } catch (std::exception &e) {
    // Errorf("init nats fail message:%s", e.what());
  }
  return false;
}

bool NatsClient::conn() {
  // Infof("nats conn start %s", m_url);

  std::cout << "NatsClient::conn()" << std::endl;
  natsOptions *opts = nullptr;
  natsStatus s = NATS_OK;

  s = natsOptions_Create(&opts);
  if (s == NATS_OK) {
    // Infof("%s nats create options OK", __FUNCTION__);
    s == natsOptions_SetPingInterval(opts, 20000);  //设置心跳间隔为2s
  } else {
    // Errorf("%s nats create options FAIL", __FUNCTION__);
    return false;
  }

  std::cout << "NatsClient::conn()-1" << std::endl;

  if (s == NATS_OK) {
    // Infof("%s nats set ping interval OK", __FUNCTION__);
    s == natsOptions_SetMaxPingsOut(opts, 5);  //设置心跳失败重试次数为5次
  } else {
    // Errorf("%s nats set ping interval FAIL", __FUNCTION__);
    return false;
  }

  if (s == NATS_OK) {
    // Infof("%s nats set max ping out OK", __FUNCTION__);
    s == natsOptions_SetMaxReconnect(opts, -1);  //设置重连次数为无限次
  } else {
    // Errorf("%s nats set max ping out FAIL", __FUNCTION__);
    return false;
  }

  if (s == NATS_OK) {
    // Infof("%s nats set max reconnect OK", __FUNCTION__);
    s == natsOptions_SetRetryOnFailedConnect(opts, true, nullptr, nullptr);  //设置初始连接失败后依旧继续尝试连接
  } else {
    // Errorf("%s nats set max reconnect FAIL", __FUNCTION__);
    return false;
  }

  if (s == NATS_OK) {
    // Infof("%s nats SetRetryOnFailedConnect OK", __FUNCTION__);
    s == natsOptions_SetURL(opts, m_url.c_str());  //设置server URL
  } else {
    // Errorf("%s nats SetRetryOnFailedConnect FAIL", __FUNCTION__);
    return false;
  }

  std::cout << "NatsClient::conn()-2" << std::endl;
  if (s == NATS_OK) {
    // Infof("%s nats SetURL OK", __FUNCTION__);
    s == natsConnection_Connect(&conn_, opts);  //建立连接
  } else {
    // Errorf("%s nats SetURL FAIL", __FUNCTION__);
    return false;
  }

  std::cout << "NatsClient::conn()-3" << std::endl;
  if (s == NATS_OK) {
    // Infof("%s nats Connect OK", __FUNCTION__);
    std::cout << "NatsClient::conn()-4" << std::endl;
    return true;
  } else {
    // Errorf("%s nats Connect FAIL", __FUNCTION__);
    std::cout << "NatsClient::conn()-5" << std::endl;
    return false;
  }

  std::cout << "NatsClient::conn()-6" << std::endl;
}

void NatsClient::disconnect() {
  // Errorf("disconnect start");
  lock_guard<mutex> lock(mutex_);
  natsConnection_Destroy(conn_);

  nats_Close();
  // Errorf("disconnect end");
}

bool NatsClient::initNats() {
  // Infof("initNats begin");
  // m_Run = true;

  if (!conn()) {
    // Errorf("%s nats connect FAIL!", __FUNCTION__);
    return false;
  }
  return true;
  /*   //数据推送线程
    auto process = [&]() {
      while (m_Run) {
        while (m_dataList.size() > 0) {
          processData();
        }
        msleep(10);
      }
    };
    std::cout << "NatsClient::initNats() 1" << std::endl;
    std::thread thp(process);
    thp.detach(); */
}

void NatsClient::processData() {
  // std::cout<<"---------------processData"<<std::endl;
  if (!((natsConnection_Status(conn_) == NATS_CONN_STATUS_CONNECTED) || natsConnection_IsDraining(conn_))) {
    if (m_dataList.size() > 100) {
      // Errorf("nats not connect, data list > 100, clear it");
      m_dataList.clear();
    }
    return;
  }
  string data = "";
  {
    lock_guard<recursive_mutex> lock(lock_);
    data = m_dataList.front();
    m_dataList.pop_front();
  }
  try {
    lock_guard<mutex> lock(mutex_);
    int dataLen = data.size();
    auto retStatus = natsConnection_Publish(conn_, m_subject.c_str(), data.c_str(), dataLen);
    ++m_pubCount;
    if (m_pubCount % 50 == 0) {
      std::cout << "natsConnection_Publish, m_subject:" << m_subject << " retStatus:" << (int)retStatus << " pubCount:" << m_pubCount << std::endl;
    }
    // Infof("address: %s", m_subject.c_str());
  } catch (exception &e) {
    m_dataList.clear();
  }
}
NatsClient::~NatsClient() {
  m_Run = false;
  disconnect();
}
NatsClient::NatsClient() { m_pubCount = 0; }
}  // namespace xboard
}  // namespace xbrother