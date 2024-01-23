#include "nats_client.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <thread>

#include "absl/strings/str_split.h"
#include "pkg/util/addr/addr_convert.h"

using namespace std;

namespace xbrother {
namespace xboard {
void msleep(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// new begin
NatsClient::NatsClient(std::shared_ptr<TNorthOption> option) : m_option(option), m_natsOpt(nullptr) {
  m_run = false;
  // m_url = m_option->sIp;
  m_subject = "xboard";  // topic写死
  m_pubCount = 0;
  if (m_option->sIp.find("xanole") != std::string::npos) {
    std::string strNats = m_option->sIp;
    auto ipKey = util::GetIpKey(strNats);
    auto vecIps = util::GetIpFromNslookup(ipKey);
    for (auto &ip : vecIps) {
      std::string modifiedStrNats = strNats;
      size_t pos = modifiedStrNats.find(ipKey);

      // 如果找到了要替换的子字符串
      if (pos != std::string::npos) {
        modifiedStrNats.replace(pos, ipKey.size(), ip);
        m_url = modifiedStrNats;
        std::cout << modifiedStrNats << std::endl;
        break;
      }
    }
    Info("xanole change url={}", m_url);
  } else {
    m_url = m_option->sIp;
    Info("no change url={}", m_url);
  }
}

bool NatsClient::Init() {
  if (natsOptions_Create(&m_natsOpt) != NATS_OK) {
    Error("natsOptions_Create failed");
    return false;
  }

  //设置心跳间隔为2s
  if (natsOptions_SetPingInterval(m_natsOpt, 20000) != NATS_OK) {
    Error("natsOptions_SetPingInterval failed");
    return false;
  }

  //设置心跳失败重试次数为5次
  if (natsOptions_SetMaxPingsOut(m_natsOpt, 5) != NATS_OK) {
    Error("natsOptions_SetMaxPingsOut failed");
    return false;
  }

  //设置重连次数为无限次
  if (natsOptions_SetMaxReconnect(m_natsOpt, -1) != NATS_OK) {
    Error("natsOptions_SetMaxReconnect failed");
    return false;
  }
  // //设置重连时间间隔
  // if (natsOptions_SetReconnectWait(m_natsOpt, 1000) != NATS_OK) {
  //   Error("natsOptions_SetReconnectWait failed");
  //   return false;
  // }

  // //设置连接超时，暂时没生效，待查看
  if (natsOptions_SetTimeout(m_natsOpt, 20) != NATS_OK) {
    Error("natsOptions_SetTimeout failed");
    return false;
  }

  //设置初始连接失败后依旧继续尝试连接
  if (natsOptions_SetRetryOnFailedConnect(m_natsOpt, true, nullptr, nullptr) != NATS_OK) {
    Error("natsOptions_SetRetryOnFailedConnect failed");
    return false;
  }

  //设置server
  std::vector<std::string> tokens = absl::StrSplit(m_url, ',');
  char srvAddr[10][64], *pSrvAddr[10];
  size_t i = 0;
  for (i = 0; i < 10 && i < tokens.size(); i++) {
    strncpy(srvAddr[i], tokens.at(i).c_str(), 64);
    pSrvAddr[i] = srvAddr[i];
    Info("cluster connect({}):{}", i, std::string(pSrvAddr[i]));
  }
  if (natsOptions_SetServers(m_natsOpt, const_cast<const char **>(pSrvAddr), i) != NATS_OK) {
    Error("natsOptions_SetServers failed");
    return false;
  }

  Info("Init client, id:{}", m_option->sId);
  return true;
}

bool NatsClient::Connect() {
  Info("Connect begin, ip:{}", m_option->sIp);
  natsStatus status = natsConnection_Connect(&m_natsConnect, m_natsOpt);
  if (status != NATS_OK) {
    Error("Connect failed, ip:{},status:{}", m_option->sIp, status);
    return false;
  }
  Info("Connect success, ip:{}", m_option->sIp);
  return true;
}

bool NatsClient::DisConnect() {
  Info("DisConnect, ip:{}", m_option->sIp);
  lock_guard<mutex> lock(m_mutex);
  natsConnection_Destroy(m_natsConnect);
  nats_Close();
  return true;
}

void NatsClient::Start() {
  Info("{}, ip: {}", __FUNCTION__, m_option->sIp);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_run = true;
    //运行
    m_threadRun = thread(&NatsClient::Run, this);
    m_threadRun.detach();
  }
}

void NatsClient::Stop() {
  Info("{}, ip: {}", __FUNCTION__, m_option->sIp);
  std::lock_guard<std::mutex> lock(m_mutex);
  if (!m_run) {
    m_run = false;
    DisConnect();
  }
}

void NatsClient::Run() {
  Info("{}, ip: {}", __FUNCTION__, m_option->sIp);
  while (m_run) {
    while (m_dataList.size() > 0) {
      ProccessSpotValue();
    }
    msleep(10);
  }
}

void NatsClient::PushValue(const std::string &spotvalue) {
  if ((natsConnection_Status(m_natsConnect) == NATS_CONN_STATUS_CONNECTED) ||
      natsConnection_IsDraining(m_natsConnect)) {
    lock_guard<std::mutex> lock(m_mutex);
    m_dataList.emplace_back(spotvalue);
  } else {
    Error("natsConnection_Status or natsConnection_IsDraining error");
  }
}

void NatsClient::PushValueNew(const std::string &spotvalue) {
  auto err = natsConnection_Publish(m_natsConnect, m_subject.c_str(), spotvalue.c_str(), spotvalue.size());
  if (err != NATS_OK) {
    Error("natsConnection_Publish error:{}, m_dataList size:{}", err, spotvalue.size());
  }
}

void NatsClient::ProccessSpotValue() {
  if (!((natsConnection_Status(m_natsConnect) == NATS_CONN_STATUS_CONNECTED) ||
        natsConnection_IsDraining(m_natsConnect))) {
    if (m_dataList.size() > 10000) {
      m_dataList.clear();
    }
    return;
  }

  try {
    lock_guard<std::mutex> lock(m_mutex);
    std::string data = m_dataList.front();
    m_dataList.pop_front();

    if (natsConnection_Publish(m_natsConnect, m_subject.c_str(), data.c_str(), data.size()) != NATS_OK) {
      Error("natsConnection_Publish error, m_dataList size:{}", m_dataList.size());
    }
  } catch (exception &e) {
    Error("ProccessSpotValue exception info:{}", e.what());
    m_dataList.clear();
  }
}

std::string NatsClient::GetConnectStatus() {
  if (m_run) {
    if ((natsConnection_Status(m_natsConnect) == NATS_CONN_STATUS_CONNECTED) ||
        natsConnection_IsDraining(m_natsConnect)) {
      return "SERVING";
    }
  }
  return "NOT_SERVING";
}

// new end
NatsClient::~NatsClient() { Stop(); }

void NatsClient::SetSubject(const std::string &subject) { m_subject = subject; }
}  // namespace xboard
}  // namespace xbrother