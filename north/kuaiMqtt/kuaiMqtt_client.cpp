#include "kuaiMqtt_client.h"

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

using namespace internal::pkg::proto::north;
using namespace internal::pkg::proto::setting_group;
using namespace internal::pkg::proto::setting;
using namespace internal::pkg::proto::event;
using internal::pkg::proto::substitute::BatchDisableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchEnableSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesRequest;
using internal::pkg::proto::substitute::BatchUpdateSubstitutesResponse;

namespace xbrother {
namespace xboard {

KuaiMqttClient::KuaiMqttClient(std::shared_ptr<KuaiMqttOption> option) : m_option(option) {
  m_pubCount = 0;
  m_isRegister = false;
  m_isConnect = false;
  m_run = false;

  m_mosq = nullptr;
  m_queueSpotValueIsFull = false;
  m_spotValueSize = 0;
  m_eventSize = 0;
  m_resourceSize = 0;
  m_allResourceSize = 0;
  m_version = "";
  m_timeLastClean = std::chrono::steady_clock::now();
}

KuaiMqttClient::~KuaiMqttClient() { Stop(); }

bool KuaiMqttClient::Init() {
  if (m_mosq != NULL || m_option == nullptr) return false;

  //创建
  m_mosq = mosquitto_new("", true, this);
  if (m_mosq == NULL) {
    Error("{} mosquitto_new failed, clientOption:{}", __FUNCTION__, m_option->ToString());
    return false;
  }

  //设置回调
  mosquitto_disconnect_callback_set(m_mosq, &KuaiMqttClient::OnDisConnect);
  mosquitto_connect_callback_set(m_mosq, &KuaiMqttClient::OnConnect);
  // mosquitto_publish_callback_set(m_mosq, &KuaiMqttClient::OnPublish);
  // mosquitto_subscribe_callback_set(m_mosq, &KuaiMqttClient::OnSubscribe);
  mosquitto_message_callback_set(m_mosq, &KuaiMqttClient::OnMessage);

  //启动
  int rc = mosquitto_loop_start(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    mosquitto_destroy(m_mosq);
    Error("mosquitto_loop_start error, errorinfo:{}", mosquitto_strerror(rc));
    return false;
  }

  Info("Init success, clientOption:{}", m_option->ToString());

  return true;
}

bool KuaiMqttClient::Connect() {
  if (IsConnect()) return true;

  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp == "") {
    m_localIp = NorthUtil::getLocalIp();
  }
  //得到密码
  // m_option->sPassword = StringForRegister(m_localIp);

  // std::string userName = "";
  // if (!IsReg()) {
  //   userName = "register";
  // } else {
  //   userName = m_token;
  // }

  if (mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("Connect mosquitto_username_pw_set failed, client id:{}", m_option->sIp);
    return false;
  }

  //连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(), m_option->port, 15);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Connect mosquitto_connect_async error, erroinfo:{}", mosquitto_strerror(rc));
    return false;
  }
  Info("Connect begin, clientOption:{}", m_option->ToString());
  return true;
}

bool KuaiMqttClient::ReConnect() {
  SetConnect(false);
  SetReg(false, "");
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp == "") {
    m_localIp = NorthUtil::getLocalIp();
  }

  if (mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("ReConnect mosquitto_username_pw_set failed, clientOption", m_option->ToString());
    return false;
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

bool KuaiMqttClient::DisConnect() {
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  if (!IsConnect()) return true;
  int rc = mosquitto_disconnect(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_disconnect error, error_info:{}", mosquitto_strerror(rc));
    return false;
  }
  return true;
}

void KuaiMqttClient::Start() {
  Info("Start client id:{}", m_option->sId);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_muOther);
    m_run = true;
    //运行
    m_threadRun = thread(&KuaiMqttClient::Run, this);
    // m_threadRun.detach();

    //监控
    m_threadMonitor = thread(&KuaiMqttClient::Monitor, this);
    // m_threadMonitor.detach();
  }
}

void KuaiMqttClient::Stop() {
  Info("Stop client id:{}", m_option->sId);
  {
    std::lock_guard<std::mutex> lock(m_muOther);
    if (m_mosq != NULL && m_run == true) {
      m_run = false;
      mosquitto_loop_stop(m_mosq, true);
      mosquitto_destroy(m_mosq);
      mosquitto_lib_cleanup();
    }
  }
  if (m_threadMonitor.joinable()) m_threadMonitor.join();
  if (m_threadRun.joinable()) m_threadRun.join();
}

void KuaiMqttClient::SetOption(std::shared_ptr<KuaiMqttOption> option) {
  Info("SetOption old_option:{}, new_option:{}", m_option->ToString(), option->ToString());
  bool bNameChange = false;
  if (m_option->sName != "" && m_option->sName != option->sName) {
    bNameChange = true;
  }

  m_option = option;
  if (bNameChange && m_run) {
    ReConnect();
  }

  if (!m_option->needTimingPush) {
    // ClearTimTimingPushMap();
  }
}

std::shared_ptr<KuaiMqttOption> KuaiMqttClient::GetOption() { return m_option; }

void KuaiMqttClient::Run() {
  //清理过期数据
  Info("Run client id:{}", m_option->sId);
  // CleanBreakCache();

  while (m_run) {
    //没数据就沉睡
    // SleepCheck();
    //调整内存大小，防止内存爆炸
    // AdjustCacheSize();
    //处理设置测点值和测点信息应答缓存
    // PreccessRespTopic();
    //处理测点信息数据
    ProccessResource();
    //处理测点缓存数据
    ProccessSpotValue();
    //处理事件缓存数据
    ProccessEvent();
  }
}

void KuaiMqttClient::InitTopic(const std::string& SN) {
  /*业务场景
  上行：数据采集--->mqtt--->第三方
  下行：第三方--->mqtt--->数据采集
  */
}

void KuaiMqttClient::OnConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  KuaiMqttClient* mqtt = (KuaiMqttClient*)obj;
  Info("==>OnConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
       mosquitto_connack_string(reason_code));
  if (reason_code == 0) {
    //正常重连成功
    mqtt->SetConnect(true);
    if (!mqtt->IsReg()) {
      mqtt->DoRegister();
    }
    // mqtt->LoadBreakCache();
    // mqtt->SetConnect(true);
    // if (!mqtt->IsReg()) {
    //   mqtt->DoRegister();
    // } else {
    //   //加载断点续传缓存文件 连接断开就加载一次
    //   mqtt->LoadBreakCache();
    // }
  } else if (reason_code == 4) {
    //重连失败，可能KE重启，需要重新发起注册
    Info("OnConnect KE restart, do connect, clientOption:{}", mqtt->GetOption()->ToString());
    mqtt->SetReg(false, "");
    mqtt->Connect();  //后续开启不断重连
  }
}

void KuaiMqttClient::OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  KuaiMqttClient* mqtt = (KuaiMqttClient*)obj;
  Error("==>OnDisConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
        mosquitto_connack_string(reason_code));
  mqtt->SetConnect(false);
  if (!mqtt->m_option->isStandard) {
    mqtt->SetReg(false, "");
    Info("Unstandard protocol do register when reconnecting");
  }
}

void KuaiMqttClient::Monitor() {
  long long int count = 0;
  while (m_run) {
    std::this_thread::sleep_for(500ms);
    count++;
    // 1分钟检测一次，如果注册没响应则重新发起
    if (count % 10 == 0) {
      if (IsConnect() && !IsReg()) {
        Info("Monitor try DoRegister, clientOption:{}", m_option->ToString());
        DoRegister();
      }
    }
  }
}

void KuaiMqttClient::SleepCheck() {
  std::this_thread::sleep_for(std::chrono::milliseconds(10));  //原来的xnorth也是沉睡10ms
}

std::string KuaiMqttClient::GetConnectStatus() {
  std::lock_guard<std::mutex> lock(m_muOther);
  if (m_isConnect) {
    if (m_isRegister) {
      if (m_run) {
        return "SERVING";
      } else {
        Error("GetConnectStatus, client is not running, clientOption:{}", m_option->ToString());
      }
    } else {
      Error("GetConnectStatus, client do not register, clientOption:{}", m_option->ToString());
    }
  } else {
    Error("GetConnectStatus, client do not connect, clientOption:{}", m_option->ToString());
  }
  return "NOT_SERVING";
}

std::string KuaiMqttClient::StringForRegister(std::string& sLocalIp) {
  std::string sHardWare = System::GetMachineType();
  if (sHardWare == "RBC02") {
    sHardWare = "彩虹C02";
  } else if (sHardWare == "RBC02-PRO") {
    sHardWare = "彩虹C02-PRO";
  } else if (sHardWare == "RBC02-PHX") {
    sHardWare = "彩虹C02凤凰端子";
  } else if (sHardWare == "FSU-AGO1") {
    sHardWare = "彩虹C02-AGO1";
  } else if (sHardWare == "RBA02") {
    sHardWare = "彩虹A02";
  } else {
    Error("{} wrong hardware type, client id:{}", __FUNCTION__, m_option->sId);
  }

  RootAttributes rootAttributes;
  rootAttributes.set_device_id(m_option->sGuid);
  rootAttributes.set_name(m_option->sName);
  rootAttributes.set_system_type(int(E_SystemType::AUorGUorKE));
  rootAttributes.set_system_name("AUorGUorKE");
  rootAttributes.set_addr(sLocalIp);
  rootAttributes.set_version("1.1.0");
  rootAttributes.set_hardware_info(sHardWare);
  std::string sOut;
  rootAttributes.SerializeToString(&sOut);
  return sOut;
}

void KuaiMqttClient::PrintPubCount(const std::string& topic) {
  m_muPubCount.lock();
  m_pubCount++;
  m_muPubCount.unlock();
  if (m_pubCount % 1000 == 0) {
    Info("==>PrintPubCount:{}, client:{}, topic:{}", m_pubCount, m_option->ToString(), topic);
  }
}

void KuaiMqttClient::DoSubscribe() {
  // Info("{} client id:{}", __FUNCTION__, m_option->sId);
  // //订阅下行设置数据
  // int rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubSetSpotValue + "#").c_str(), 1);
  // if (rc != MOSQ_ERR_SUCCESS) {
  //   Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  // }
  // //订阅下行拉取测点信息
  // rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubGetResource + "#").c_str(), 1);
  // if (rc != MOSQ_ERR_SUCCESS) {
  //   Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  // }

  // //订阅下行事件确认
  // rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubSetEvent + "#").c_str(), 1);
  // if (rc != MOSQ_ERR_SUCCESS) {
  //   Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  // }
}

void KuaiMqttClient::RemoveBreakCacheDir() {
  //   std::string sCmd = "rm -rf " + m_breakCacheDir;
  //   int rtn = system(sCmd.c_str());
  //   Info("{} clientOption:{}, rtn:{}, cmd:{} ", __FUNCTION__, m_option->ToString(), rtn, sCmd);
  // }
}
void KuaiMqttClient::DoRegister() {
  Info("{} client id:{}", __FUNCTION__, m_option->sId);
  //设置账号密码
  int rc = MOSQ_ERR_SUCCESS;
  rc = mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), m_option->sPassword.c_str());
  // if (rc != MOSQ_ERR_SUCCESS) {
  //   Error("DoRegister mosquitto_username_pw_set error, info:{}, clientOption:{}", mosquitto_strerror(rc),
  //         m_option->ToString());
  // }
  // if (!m_option->isStandard) {
  //   UnStandardStep();
  // } else {
  //   rc = mosquitto_subscribe(m_mosq, NULL, m_topicPubReg.c_str(), 1);
  //   if (rc != MOSQ_ERR_SUCCESS) {
  //     Error("DoRegister mosquitto_subscribe error, info:{}, clientOption:{}", mosquitto_strerror(rc),
  //           m_option->ToString());
  //   }
  // }
}
void KuaiMqttClient::UnStandardStep() {
  SetReg(true, m_option->sGuid.c_str());
  // MqttCenter::GetInstance().NotifyXwebPushResource(this);
  DoSubscribe();
  //注册成功也加载一次缓存
  // LoadBreakCache();
}

void KuaiMqttClient::OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos) {
  KuaiMqttClient* mqtt = (KuaiMqttClient*)obj;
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

void KuaiMqttClient::OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg) {
  //
}

void KuaiMqttClient::OnPublish(struct mosquitto* mosq, void* obj, int mid) {}

void KuaiMqttClient::PushResource(const std::string& resource) {
  std::lock_guard<std::mutex> lock(m_muResource);
  m_queueResource.emplace(resource);
  m_resourceSize += resource.size();
}

void KuaiMqttClient::PushValue(const std::string& spotvalue) {
  //如果周期变化推送

  std::lock_guard<std::mutex> lock(m_muSpotValue);
  m_queueSpotValue.emplace(spotvalue);
  m_spotValueSize += spotvalue.size();
}

void KuaiMqttClient::PushEvent(const std::string& event) {
  std::lock_guard<std::mutex> lock(m_muEvent);
  m_queueEvent.emplace(event);
  m_eventSize += event.size();
}

bool KuaiMqttClient::Preprocess(std::shared_ptr<SpotValue>& header, std::shared_ptr<std::vector<SpotValue>>& body) {
  //兼容旧版本以标准化ID构成的resource_id
  if (m_version.empty()) {
    for (auto it = body->begin(); it != body->end(); ++it) {
      it->resource_id = header->resource_id + "_" + it->standard_id;
    }
  }
  if (!m_option->needTimingPush) return true;
  if (body->empty()) {
    uint64 t = header->timestamp;
    std::string id = header->resource_id;
    int s = header->status;
    if (IsConnect() && IsReg()) {
      s = s << 2 | 1;
    } else {
      s = s << 2 | 0;
    }
    auto rec = m_mapTimingpush.find(id);
    if (rec == m_mapTimingpush.end()) {
      m_mapTimingpush[id] = make_pair(t, s);

    } else if (t - rec->second.first >= m_option->iPushInterval * 60 || s != rec->second.second) {
      rec->second.first = t;
      rec->second.second = s;
      return true;
    } else {
      return false;
    }
  }

  for (auto it = body->begin(); it != body->end();) {
    uint64 t = it->timestamp;

    std::string id = it->resource_id;
    int s = it->status;
    if (IsConnect() && IsReg()) {
      s = s << 2 | 1;
    } else {
      s = s << 2 | 0;
    }
    auto rec = m_mapTimingpush.find(id);
    if (rec == m_mapTimingpush.end()) {
      m_mapTimingpush[id] = make_pair(t, s);
      ++it;
      continue;
    } else if (t - rec->second.first >= m_option->iPushInterval * 60 || s != rec->second.second) {
      rec->second.first = t;
      rec->second.second = s;
      ++it;
      continue;
    } else {
      it = body->erase(it);
    }
  }
  if (body->empty()) return false;
  return true;
}

void KuaiMqttClient::ProccessResource() {
  if (m_queueResource.empty()) {
    return;
  }
}

void KuaiMqttClient::ProccessSpotValue() {
  if (m_queueSpotValue.empty()) {
    return;
  }
}

void KuaiMqttClient::ProccessEvent() {
  if (m_queueEvent.empty()) {
    return;
  }

  // //处理策略：根据缓存数据的大小进行处理，只要有数据就进行处理
  // while (m_queueEvent.size() > 0 && m_run) {
  //   auto curTime = std::chrono::steady_clock::now();
  //   auto dataDuration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastEventProcTime);
  //   if (m_eventSize * 2 < MQTT_MAX_VALUE_LIST_SIZE) {
  //     int iCount = 0;
  //     if (!IsConnect() && m_option->needBreakCache) {
  //       iCount = 60;  //未达到大小,1分钟存一次文件
  //     } else {
  //       iCount = 2;
  //     }
  //     if (dataDuration.count() < iCount) {
  //       break;
  //     }
  //   }

  //   m_lastEventProcTime = curTime;
  //   string sPayload = "";
  //   {
  //     std::lock_guard<std::mutex> guard(m_muEvent);
  //     int i_sendcount = 0;
  //     while (!m_queueEvent.empty() && i_sendcount < 100 && m_run) {
  //       sPayload += m_queueEvent.front();
  //       m_eventSize -= m_queueEvent.front().size();
  //       m_queueEvent.pop();
  //       ++i_sendcount;
  //     }
  //   }

  //   bool bRet = PushToServer(sPayload, m_topicPubEvent, 1, 0);
  //   if (!bRet) {
  //     //发送失败，判断为离线
  //     if (m_option->needBreakCache) {
  //       // WriteBreakCache(sPayload.c_str(), sPayload.size());
  //     }
  //   }
  // }
}

void KuaiMqttClient::PreccessRespTopic() {
  while (!m_queueRespTopic.empty() && m_run) {
    std::lock_guard<std::mutex> guard(m_muRespTopic);
    string resTopic = m_queueRespTopic.front();
    m_queueRespTopic.pop();
    PushToServer("", resTopic, 0, 0);
  }
}

void KuaiMqttClient::ClearResource() {
  // m_allResourceSize = 0;
  // std::string sClearTopic = m_topicPubResource + "/Xdr-Resource-Full-Dose";
  // Info("client id:{}, ClearResource push topic:{}", m_option->sId, sClearTopic.c_str());
  // PushToServer("", sClearTopic, 0, 0);
}

void KuaiMqttClient::PushRespTopic(const std::string& respTopic) {
  // Info("{} client id:{}, topic:{}", __FUNCTION__, m_option->sId, respTopic.c_str());
  // std::lock_guard<std::mutex> guard(m_muRespTopic);
  // m_queueRespTopic.push(respTopic);
}

// void KuaiMqttClient::AdjustCacheSize() {
//内存队列过长，清除队列
//测点值缓存
// if (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE && m_queueSpotValue.size() > 100) {
//   std::lock_guard<std::mutex> guard(m_muSpotValue);
//   Error("AdjustCacheSize spotvalue queue is full!, client id:{}, size:{}", m_option->sId, m_spotValueSize);
//   while (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE * 0.8) {
//     m_spotValueSize -= m_queueSpotValue.front().size();
//     if (!m_queueSpotValue.empty()) {
//       m_queueSpotValue.pop();
//     }
//   }
// }

// //测点信息缓存
// if (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE && m_queueResource.size() > 100) {
//   std::lock_guard<std::mutex> guard(m_muResource);
//   Error("AdjustCacheSize resource  queue is full!, client id:{}, size:{}", m_option->sId, m_resourceSize);
//   while (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE * 0.8) {
//     m_resourceSize -= m_queueResource.front().size();
//     if (!m_queueResource.empty()) {
//       m_queueResource.pop();
//     }
//   }
// }

// //事件信息缓存
// if (m_eventSize > MQTT_MAX_VALUE_LIST_SIZE && m_queueEvent.size() > 100) {
//   std::lock_guard<std::mutex> guard(m_muEvent);
//   Error("AdjustCacheSize spotvalue queue is full!, client id:{}, size:{}", m_option->sId, m_eventSize);
//   while (m_eventSize > MQTT_MAX_VALUE_LIST_SIZE * 0.8) {
//     m_eventSize -= m_queueEvent.front().size();
//     if (!m_queueEvent.empty()) {
//       m_queueEvent.pop();
//     }
//   }
// }

// //清除过期的持久化数据
// auto curTime = std::chrono::steady_clock::now();
// auto duration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_timeLastClean);
// if (duration.count() > 300) {  // 300s
//   CleanBreakCache();
//   m_timeLastClean = std::chrono::steady_clock::now();
// }
// }

// void KuaiMqttClient::WriteBreakCache(const char* data, int len) {
// }

// void KuaiMqttClient::ReadBreakCache() {
// }

// void KuaiMqttClient::CleanBreakCache() {
// }

bool KuaiMqttClient::PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos,
                                  const uint& retained) {
  PrintPubCount(topic);
  if (m_run && IsConnect() && IsReg()) {
    int rc = mosquitto_publish(m_mosq, NULL, topic.c_str(), payloadLen, payloadData, 0, false);
    if (rc == MOSQ_ERR_SUCCESS) {
      return true;
    } else {
      Debug("PushToServer id:{}, mosquitto_publish error, info:{}", m_option->sId, mosquitto_strerror(rc));
    }
  }
  return false;
}

bool KuaiMqttClient::PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos,
                                  const uint& retained) {
  //不处理压缩
  return PushToServer((void*)payloadData.c_str(), payloadData.length(), topic, Qos, retained);
}

// void KuaiMqttClient::ClearTimTimingPushMap() { m_mapTimingpush.clear(); }

bool KuaiMqttClient::QueueSpotValueIsFull() { return m_queueSpotValueIsFull; }

// void KuaiMqttClient::SetSpotValueMutex(bool isfull) {
//   m_muSpotvalueIsfull.lock();
//   m_queueSpotValueIsFull = isfull;
//   m_muSpotvalueIsfull.unlock();
// }

//获取成员变量函数
mosquitto* KuaiMqttClient::GetMos() { return m_mosq; }

bool KuaiMqttClient::IsReg() {
  std::lock_guard<std::mutex> lock(m_muOther);
  return m_isRegister;
}

bool KuaiMqttClient::IsConnect() {
  std::lock_guard<std::mutex> lock(m_muOther);
  return m_isConnect;
}

void KuaiMqttClient::SetReg(bool reg, const std::string& token) {
  std::lock_guard<std::mutex> lock(m_muOther);
  m_token = token;
  m_isRegister = reg;
}

void KuaiMqttClient::SetVersion(const std::string& ver) {
  std::lock_guard<std::mutex> lock(m_muOther);

  m_version = ver;
}
bool KuaiMqttClient::IsNewVersionKE() {
  // XTWIN:new  V3R4:old
  return m_version == "XTWIN";
}
void KuaiMqttClient::SetConnect(bool flag) {
  std::lock_guard<std::mutex> lock(m_muOther);
  m_isConnect = flag;
}

std::string packageParam(const std::string& param, const std::string& url, const std::string& request) {
  nlohmann::json requestJson;
  requestJson["param"] = param;
  requestJson["url"] = url;
  requestJson["requestBody"] = request;
  return requestJson.dump();
}

}  // namespace xboard
}  // namespace xbrother