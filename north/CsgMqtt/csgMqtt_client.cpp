#include "csgMqtt_client.h"

#include <string.h>
#include <sys/time.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>

#include "north/util/shell_util.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

namespace xbrother {
namespace xboard {

CsgMqttClient::CsgMqttClient() {
  m_isRegister = false;
  m_isConnect = false;
  m_run = false;
  importFlag = false;
  au02InfoTimestamp = 0;
  lastPushTime = 0;

  m_mosq = nullptr;

  resourceMgr = std::make_shared<ResourceMgr>();
}

CsgMqttClient::CsgMqttClient(std::shared_ptr<CsgMqttOption> option) : m_option(option) {
  m_isRegister = false;
  m_isConnect = false;
  m_run = false;
  importFlag = false;
  au02InfoTimestamp = 0;

  m_mosq = nullptr;
}

CsgMqttClient::~CsgMqttClient() { Stop(); }

bool CsgMqttClient::Init() {
  Error("csgshou mqtt init step 1");
  if (m_mosq != NULL || m_option == nullptr) return false;
  Error("csgshou mqtt init step 2");
  if (!resourceMgr->Init(m_option)) {
    Error("csgshou mqtt init faild: parse file :{} faild", GetResourceFilePath());
    return false;
  }
  Error("csgshou mqtt init step 3");
  if (!resourceMgr->isReg) {
    resource::SHRCenter::GetInstance().Attach(resourceMgr);
    resourceMgr->isReg = true;
  }
  Error("csgshou mqtt init step 4");
  au02InfoTimestamp = 0;

  //创建
  m_mosq = mosquitto_new(m_option->sGuid.c_str(), true, this);
  if (m_mosq == NULL) {
    Error("{} mosquitto_new failed, clientOption:{}", __FUNCTION__, m_option->ToString());
    return false;
  }
  Error("csgshou mqtt init step 5");
  //设置回调
  mosquitto_disconnect_callback_set(m_mosq, &CsgMqttClient::OnDisConnect);
  mosquitto_connect_callback_set(m_mosq, &CsgMqttClient::OnConnect);
  mosquitto_message_callback_set(m_mosq, &CsgMqttClient::OnMessage);

  //启动
  int rc = mosquitto_loop_start(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    mosquitto_destroy(m_mosq);
    Error("mosquitto_loop_start error, errorinfo:{}", mosquitto_strerror(rc));
    return false;
  }

  Info("Init success, clientOption:{}", m_option->ToString());
  mosquitto_int_option(m_mosq, MOSQ_OPT_PROTOCOL_VERSION, MQTT_PROTOCOL_V5);
  return true;
}

 bool CsgMqttClient::ReloadResource() {
  if (!resourceMgr->Init(m_option)) {
    Error("csgshou mqtt init faild: parse file :{} faild", GetResourceFilePath());
    return false;
  }
  if (!resourceMgr->isReg) {
    resource::SHRCenter::GetInstance().Attach(resourceMgr);
    resourceMgr->isReg = true;
  }
  return true;
 }
 
bool CsgMqttClient::Connect() {
  if (IsConnect()) return true;

  // m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  // if (m_localIp == "") {
  //   m_localIp = NorthUtil::getLocalIp();
  // }

  if (!m_option->sName.empty()) {
    const char* password;
    if (m_option->sPassword.empty()) {
      password = NULL;
    } else {
      password = m_option->sPassword.c_str();
    }
    if (mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), password) != MOSQ_ERR_SUCCESS) {
      Error("Connect mosquitto_username_pw_set failed, client id:{}", m_option->sIp);
      return false;
    }
  }

  //连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(), m_option->port, 30);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Connect mosquitto_connect_async error, erroinfo:{}", mosquitto_strerror(rc));
    return false;
  }
  Info("Connect begin, clientOption:{}", m_option->ToString());
  return true;
}

bool CsgMqttClient::ReConnect() {
  SetConnect(false);
  SetReg(false, "");

  if (!m_option->sName.empty()) {
    const char* password;
    if (m_option->sPassword.empty()) {
      password = NULL;
    } else {
      password = m_option->sPassword.c_str();
    }
    if (mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), password) != MOSQ_ERR_SUCCESS) {
      Error("Connect mosquitto_username_pw_set failed, client id:{}", m_option->sIp);
      return false;
    }
  }

  //连接
  int rc = mosquitto_reconnect_async(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("ReConnect mosquitto_reconnect_async error, error_info:{}", mosquitto_strerror(rc));
    return false;
  }
  Info("ReConnect success, clientOption:{}", m_option->ToString());
  return true;
}

bool CsgMqttClient::DisConnect() {
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  if (!IsConnect()) return true;
  int rc = mosquitto_disconnect(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_disconnect error, error_info:{}", mosquitto_strerror(rc));
    return false;
  }
  return true;
}

bool CsgMqttClient::Start() {
  Info("Start client id:{}", m_option->sId);
  if (!m_run) {
    Info("CsgMqttClient::Start() one run {}", m_run);
    bool res = Init();
    if (!res) {
      Error("CsgShou mqtt start init failed!");
      return false;
    }
    Connect();
    {
      std::lock_guard<std::mutex> lock(m_muOther);
      m_run = true;
    }
    //运行
    m_threadRun = thread(&CsgMqttClient::Run, this);

    //监控
    m_threadMonitor = thread(&CsgMqttClient::Monitor, this);

    //推送
    m_threadPush = thread(&CsgMqttClient::PushDataInterval, this);
  } else {
    Info("CsgMqttClient::Start() reload {}", m_run);
    if (!ReloadResource()) {
      Error("CsgShou mqtt reload resource failed!");
      return false;
    }
  }
  return true;
}

void CsgMqttClient::Stop() {
  if (m_mosq != NULL && m_run == true) {
    m_run = false;
    mosquitto_loop_stop(m_mosq, true);
    DisConnect();
    mosquitto_destroy(m_mosq);
    mosquitto_lib_cleanup();
    m_mosq = nullptr;

    if (m_threadMonitor.joinable()) m_threadMonitor.join();
    if (m_threadRun.joinable()) m_threadRun.join();
    if (m_threadPush.joinable())
      m_threadPush.join();

    Info("Stop client id:{}", m_option->sId);
  }
}

void CsgMqttClient::SetOption(std::shared_ptr<CsgMqttOption> option) {
  Info("SetOption :{}", option->ToString());
  m_option = option;
}

std::shared_ptr<CsgMqttOption> CsgMqttClient::GetOption() { return m_option; }

void CsgMqttClient::Run() {
  Info("Run client id:{}", m_option->sId);

  while (m_run) {
    //没数据就沉睡
    SleepCheck();

    //处理测点缓存数据
    ProccessSpotValue();
    //处理事件缓存数据
    ProccessEvent();
  }
  Info(" client id:{} stop push value", m_option->sId);
}

void CsgMqttClient::OnConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  CsgMqttClient* mqtt = (CsgMqttClient*)obj;
  Info("==>OnConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
       mosquitto_connack_string(reason_code));
  if (reason_code == 0) {
    //正常重连成功
    mqtt->SetConnect(true);
    //注册
    // if (!mqtt->IsReg()) {
    //   mqtt->DoRegister();
    // }
  } else if (reason_code == 4) {
    //重连失败，可能KE重启，需要重新发起注册
    Info("OnConnect KE restart, do connect, clientOption:{}", mqtt->GetOption()->ToString());
    mqtt->Connect();  //后续开启不断重连
  }
}

void CsgMqttClient::OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  CsgMqttClient* mqtt = (CsgMqttClient*)obj;
  Error("==>OnDisConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
        mosquitto_connack_string(reason_code));
  mqtt->SetConnect(false);
  if (!mqtt->m_option->isStandard) {
    mqtt->SetReg(false, "");
    Info("Unstandard protocol do register when reconnecting");
  }
}

void CsgMqttClient::Monitor() {
  while (m_run) {
    std::this_thread::sleep_for(500ms);
    //CheckAndPushAU02Info();
    //CheckAndPushAlarmKeepAlive();
    //检查
  }
}

void CsgMqttClient::PushDataInterval() {
  int interval = resourceMgr->GetPushInterval();
  while (m_run) {
    std::this_thread::sleep_for(100ms);
    int64_t timeNow = std::time(nullptr);
    if (timeNow - lastPushTime >= interval) {
      lastPushTime = timeNow;
      auto boards = resourceMgr->GetBoards();
      Error("PushDataInterval board num {}", boards.size());
      //遍历快照推送设备数据到队列
      for (auto& boardID : boards) {
        Debug("PushDataInterval boardID {}", boardID);
        auto deviceValue = resourceMgr->GetDeviceData(boardID);
        if (deviceValue.first.empty() || deviceValue.second.empty()) {
          Error("PushDataInterval boardID {} is empty", boardID);
          continue;
        } else {
          Error("PushDataInterval boardID {} success", boardID);
          std::lock_guard<std::mutex> lock1(m_muSpotValue);
          m_queueDeviceValue.emplace(deviceValue);
        }
      }
    }
  }
}

void CsgMqttClient::SleepCheck() {
  std::this_thread::sleep_for(std::chrono::milliseconds(10));  //原来的xnorth也是沉睡10ms
}

std::string CsgMqttClient::GetConnectStatus() {
  std::lock_guard<std::mutex> lock(m_muOther);
  if (m_isConnect) {
    return "SERVING";
  }
  return "NOT_SERVING";
}

void CsgMqttClient::PrintPubCount(const std::string& topic) {
  Debug("push topic {}", topic);
}

bool CsgMqttClient::getImportFlag() {
  return importFlag;
}

    void CsgMqttClient::DoRegister() {
      Info("{} client id:{}", __FUNCTION__, m_option->sId);
      //设置账号密码
      int rc = MOSQ_ERR_SUCCESS;
      rc = mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), m_option->sPassword.c_str());
    }

    void CsgMqttClient::OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos) {
      CsgMqttClient* mqtt = (CsgMqttClient*)obj;
      Info("==>OnSubscribe, clientOption:{}", mqtt->GetOption()->ToString());
      bool have_subscription = false;

      for (int i = 0; i < qos_count; i++) {
        if (granted_qos[i] <= 2) {
          have_subscription = true;
        }
      }
      if (have_subscription == false) {
        Error("{}, error: All subscriptions rejected", __FUNCTION__);
      }
    }

    void CsgMqttClient::OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg) {
      //
    }

    void CsgMqttClient::OnPublish(struct mosquitto* mosq, void* obj, int mid) {}

    void CsgMqttClient::PushValue(const std::shared_ptr<SpotValue>& boardInfo,
                                   const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
      //周期变化推送,将实时值和事件压入队列
      std::vector<std::string> alarms;
      Error("csgshou CsgMqttClient::PushValue step 1");
      auto deviceValue = resourceMgr->UpdateSpotValue(boardInfo, spotValues, alarms);
      Error("csgshou CsgMqttClient::PushValue step 2");
      if (deviceValue.first.empty() || deviceValue.second.empty()) {
        Error("csgshou CsgMqttClient::PushValue first {}, second {}", deviceValue.first.empty(), deviceValue.second.empty());
        return;
      } else {
        {
          Error("csgshou CsgMqttClient::PushValue success {}", deviceValue.first);
          std::lock_guard<std::mutex> lock1(m_muSpotValue);
          m_queueDeviceValue.emplace(deviceValue);
        }        
      }
    }

    void CsgMqttClient::PushEvent(const std::string& event) {
      std::lock_guard<std::mutex> lock(m_muEvent);
      m_queueEvent.emplace(event);
    }

    void CsgMqttClient::ProccessResource() {
    }

    void CsgMqttClient::ProccessSpotValue() {
      Error("ProccessSpotValue mqueue status {}, m_run: {}", m_queueDeviceValue.empty(), m_run);
      std::lock_guard<std::mutex> guard(m_muSpotValue);
      while (!m_queueDeviceValue.empty() && m_run) {
        auto pairVal = m_queueDeviceValue.front();
        std::string topic = resourceMgr->GetDeviceDataTopicByRid(pairVal.first);
        Error("ProccessSpotValue topic {}, data {}", topic, pairVal.second);
        PushToServer(pairVal.second, topic, 1, true);
        m_queueDeviceValue.pop();
      }
    }

    void CsgMqttClient::ProccessEvent() {
      if (m_queueEvent.empty()) {
        return;
      }
    }

    bool CsgMqttClient::PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos,
                                      bool retained) {
      PrintPubCount(topic);
      if (m_run && IsConnect()) {
        int rc = mosquitto_publish(m_mosq, NULL, topic.c_str(), payloadLen, payloadData, 0, retained);
        if (rc == MOSQ_ERR_SUCCESS) {
          return true;
        } else {
          Debug("PushToServer id:{}, mosquitto_publish error, info:{}", m_option->sId, mosquitto_strerror(rc));
        }
      }
      return false;
    }

    bool CsgMqttClient::PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos,
                                      bool retained) {
      //不处理压缩
      return PushToServer((void*)payloadData.c_str(), payloadData.length(), topic, Qos, retained);
    }

    // void CsgMqttClient::ClearTimTimingPushMap() { m_mapTimingpush.clear(); }

    // void CsgMqttClient::SetSpotValueMutex(bool isfull) {
    //   m_muSpotvalueIsfull.lock();
    //   m_queueSpotValueIsFull = isfull;
    //   m_muSpotvalueIsfull.unlock();
    // }

    //获取成员变量函数
    mosquitto* CsgMqttClient::GetMos() { return m_mosq; }

    bool CsgMqttClient::IsReg() {
      std::lock_guard<std::mutex> lock(m_muOther);
      return m_isRegister;
    }

    bool CsgMqttClient::IsConnect() {
      std::lock_guard<std::mutex> lock(m_muOther);
      return m_isConnect;
    }

    bool CsgMqttClient::GetStatus() {
      return m_run;
    }

    void CsgMqttClient::SetReg(bool reg, const std::string& token) {
      std::lock_guard<std::mutex> lock(m_muOther);
      // m_token = token;
      // m_isRegister = reg;
    }

    void CsgMqttClient::SetVersion(const std::string& ver) {
      std::lock_guard<std::mutex> lock(m_muOther);

      // m_version = ver;
    }
    bool CsgMqttClient::IsNewVersionKE() {
      // XTWIN:new  V3R4:old
      // return m_version == "XTWIN";
    }
    void CsgMqttClient::SetConnect(bool flag) {
      std::lock_guard<std::mutex> lock(m_muOther);
      m_isConnect = flag;
    }

    std::string CsgMqttClient::GetResourceFilePath() {
      return resourceMgr->GetFilePath();
    }

    std::string CsgMqttClient::GetTemResourceFilePath() {
      return resourceMgr->GetTemFilePath();
    }

    void CsgMqttClient::MoveTemResourceFile() {
      resourceMgr->MoveTemFilePath();
    }

    bool CsgMqttClient::CheckTemFile(std::string& result) {
      bool ret = resourceMgr->CheckTemFile();
      if (!ret) {
        result += "配置表解析错误";
        return false;
      }
      return true;
    }

    void CsgMqttClient::CleanTemFile() {
      resourceMgr->CleanTemFile();
    }

    void CsgMqttClient::CheckResource() {
      std::string file = GetResourceFilePath();
      Error("CheckResource file path:{}", file);
      if (access(file.c_str(), F_OK) != 0) {
        resourceMgr->CreatResource();
      }
    }

    std::string packageParam(const std::string& param, const std::string& url, const std::string& request) {
      try {
        nlohmann::json requestJson;
        requestJson["param"] = param;
        requestJson["url"] = url;
        requestJson["requestBody"] = request;
        return requestJson.dump();
      } catch (const nlohmann::json::exception& e) {
        Error("packageParam JSON error: {} (type_error.305 means trying to use string key on array)", e.what());
        return "";
      } catch(...) {
        Error("packageParam unkown error");
        return "";
      }
    }

    }  // namespace xboard
}  // namespace xbrother