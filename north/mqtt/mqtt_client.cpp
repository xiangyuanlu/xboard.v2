#include "mqtt_client.h"

#include <string.h>
#include <sys/time.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <thread>

using namespace internal::pkg::proto::north;

namespace xbrother {
namespace xboard {

MqttClient::MqttClient(std::shared_ptr<TNorthOption> option) : m_option(option) {
  m_pubCount = 0;
  m_isRegister = false;
  m_isConnect = false;
  m_run = false;
  m_breakCacheDir = "/media/mmcblk0p1/breakCache";
  m_mosq = nullptr;
  m_queueSpotValueIsFull = false;
  m_spotValueSize = 0;
  m_resourceSize = 0;
  m_allResourceSize = 0;
}

MqttClient::~MqttClient() {
  std::cout << "~MqttClient" << std::endl;
  Stop();
}

bool MqttClient::Init() {
  std::cout << "MqttClient::Init" << std::endl;
  if (m_mosq != NULL || m_option == nullptr) return false;

  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());

  //填充topic
  InitTopic(m_option->sGuid);
  //创建
  m_mosq = mosquitto_new(m_option->sGuid.c_str(), true, this);
  if (m_mosq == NULL) {
    Error("{} mosquitto_new failed, guid:{}, ip:{}", __FUNCTION__, m_option->sGuid, m_option->sIp);
    std::cout << "mosquitto_new sGuid:" << m_option->sGuid << std::endl;
    return false;
  }

  //设置回调
  mosquitto_disconnect_callback_set(m_mosq, &MqttClient::OnDisConnect);
  mosquitto_connect_callback_set(m_mosq, &MqttClient::OnConnect);
  // mosquitto_publish_callback_set(m_mosq, &MqttClient::OnPublish);
  mosquitto_subscribe_callback_set(m_mosq, &MqttClient::OnSubscribe);
  mosquitto_message_callback_set(m_mosq, &MqttClient::OnMessage);

  //启动
  int rc = mosquitto_loop_start(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    mosquitto_destroy(m_mosq);
    // std::cout << "mosquitto_loop_start failed, erromsg:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_loop_start //Error, erro//Info:{}", __FUNCTION__, mosquitto_strerror(rc));
    return false;
  }

  return true;
}

bool MqttClient::Connect() {
  if (IsConnect()) return true;
  std::cout << "MqttClient::Connect" << std::endl;
  //得到密码
  m_option->sPassword = GetPassWordByOption();

  std::string userName = "";
  if (!IsReg()) {
    // m_option->sName = "register";
    userName = "register";
  } else {
    // m_option->sName = m_token;
    userName = m_token;
  }

  if (mosquitto_username_pw_set(m_mosq, userName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("{} mosquitto_username_pw_set failed, ip:{}", __FUNCTION__, m_option->sGuid, m_option->sIp);
    std::cout << "mosquitto_username_pw_set sName:" << m_option->sName << " pwd:" << m_option->sPassword << std::endl;
    return false;
  }

  std::cout << "mosquitto_connect_async :" << m_option->ToString() << std::endl;
  //连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(), m_option->port, 15);
  if (rc != MOSQ_ERR_SUCCESS) {
    // mosquitto_destroy(m_mosq);
    // std::cout << "mosquitto_connect_async //Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_connect_async //Error, erro//Info:{}", __FUNCTION__, mosquitto_strerror(rc));
    return false;
  }
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  return true;
}

bool MqttClient::ReConnect() {
  SetConnect(false);
  SetReg(false, "");
  std::cout << "---------------MqttClient::ReConnect-------------" << std::endl;
  //得到密码
  m_option->sPassword = GetPassWordByOption();

  std::string userName = "";
  if (!IsReg()) {
    userName = "register";
  } else {
    userName = m_token;
  }

  if (mosquitto_username_pw_set(m_mosq, userName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("{} mosquitto_username_pw_set failed, ip:{}", __FUNCTION__, m_option->sGuid, m_option->sIp);
    std::cout << "mosquitto_username_pw_set sName:" << m_option->sName << " pwd:" << m_option->sPassword << std::endl;
    return false;
  }

  std::cout << "mosquitto_reconnect_async :" << m_option->ToString() << std::endl;
  //连接
  int rc = mosquitto_reconnect_async(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    // mosquitto_destroy(m_mosq);
    // std::cout << "mosquitto_connect_async //Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_connect_async //Error, erro//Info:{}", __FUNCTION__, mosquitto_strerror(rc));
    return false;
  }
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  return true;
}

bool MqttClient::DisConnect() {
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  if (!IsConnect()) return true;
  int rc = mosquitto_disconnect(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    // mosquitto_destroy(m_mosq);
    std::cout << "mosquitto_disconnect //Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_disconnect //Error, erro//Info:{}", __FUNCTION__, mosquitto_strerror(rc));
    return false;
  }
  return true;
}

std::string MqttClient::GetPassWordByOption() {
  //注册信息
  std::cout << "GetPassWordByOption" << std::endl;
  RootAttributes ra;
  ra.set_device_id(m_option->sGuid.c_str());
  ra.set_name(m_option->sName.c_str());

  //测试IP有点不对，这里待询问
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp == "") {
    std::cout << "getLocalIp" << std::endl;
    m_localIp = NorthUtil::getLocalIp();
  }
  ra.set_addr(m_localIp.c_str());
  std::cout << "==========m_localIp:" << m_localIp << std::endl;
  Info("{} m_localIp:{}", __FUNCTION__, m_localIp);
  return ra.SerializeAsString();
}

void MqttClient::LoadBreakCache() {
  Info("{}", __FUNCTION__);
  //启动线程读取断点续传文件数据，重新发送
  auto func = [&]() { ReadBreakCache(); };
  thread th(func);
  th.detach();
}

void MqttClient::Start() {
  std::cout << "MqttClient::Start" << std::endl;
  Info("{}", __FUNCTION__);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_muOther);
    m_run = true;
    //运行
    m_threadRun = thread(&MqttClient::Run, this);
    m_threadRun.detach();

    //监控
    m_threadMonitor = thread(&MqttClient::Monitor, this);
    m_threadMonitor.detach();
  }
}

void MqttClient::Stop() {
  Info("{}", __FUNCTION__);
  std::cout << "MqttClient::Stop" << std::endl;
  std::lock_guard<std::mutex> lock(m_muOther);
  if (m_mosq != NULL && m_run == true) {
    std::cout << "MqttClient::Stop1" << std::endl;
    m_run = false;
    mosquitto_disconnect(m_mosq);
    mosquitto_loop_stop(m_mosq, true);
    mosquitto_destroy(m_mosq);
    mosquitto_lib_cleanup();
  }
}

void MqttClient::SetOption(std::shared_ptr<TNorthOption> option) {
  Info("{} old_option:{}, new_option:{}", __FUNCTION__, m_option->ToString(), option->ToString());
  std::cout << "===========SetOption" << std::endl;
  bool bNameChange = false;
  if (m_option->sName != "" && m_option->sName != option->sName) {
    std::cout << "===========SetOption1" << std::endl;
    std::cout << "m_option->sName:" << m_option->sName << "|" << option->sName << std::endl;
    bNameChange = true;
  }

  m_option = option;
  if (bNameChange && m_run) {
    std::cout << "===========SetOption2" << std::endl;
    ReConnect();
  }

  if (!m_option->needTimingPush) {
    ClearTimTimingPushMap();
  }
}

std::shared_ptr<TNorthOption> MqttClient::GetOption() { return m_option; }

void MqttClient::Run() {
  //清理过期数据
  std::cout << "MqttClient::Run， run:" << m_run << std::endl;
  CleanBreakCache();

  while (m_run) {
    //没数据就沉睡
    SleepCheck();
    //调整内存大小，防止内存爆炸
    AdjustCacheSize();
    //处理设置测点值和测点信息应答缓存
    PreccessRespTopic();
    //处理测点信息数据
    ProccessResource();
    //处理测点缓存数据
    ProccessSpotValue();
  }
  std::cout << "=========================run end" << std::endl;
  Info("{} run end, clientOption:{}", __FUNCTION__, m_option->ToString());
}

void MqttClient::InitTopic(const std::string& SN) {
  /*业务场景
  上行：数据采集--->mqtt--->第三方
  下行：第三方--->mqtt--->数据采集
  */
  //上行注册
  m_topicPubReg = "mrpc/response/" + SN + "/xbt.v2.SouthCtrl/Register";
  //上行推送测点值
  m_topicPubSpotValue = "xlink/v1/" + SN + "/bizmod.UpSide/PushValue";
  //上行推送测点信息
  m_topicPubResource = "xlink/v1/" + SN + "/bizmod.UpSide/PushResource";
  //下行设置测点值 请求
  m_topicSubSetSpotValue = "mrpc/request/" + SN + "/bizmod.DownSide/SetValue/";
  //下行设置测点值 回调
  m_topicPubSetSpotValue = "mrpc/response/" + SN + "/bizmod.DownSide/SetValue/";
  //下行获取测点信息 请求
  m_topicSubGetResource = "mrpc/request/" + SN + "/bizmod.DownSide/GetResource/";
  //下行获取测点信息 回调
  m_topicPubGetResource = "mrpc/response/" + SN + "/bizmod.DownSide/GetResource/";
  //断点续传
  m_topicPubHistory = "xlink/v1/" + SN + "/bizmod.UpSide/PushHistoryValue";
}

void MqttClient::OnConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  std::cout << "OnConnect:" << mosquitto_connack_string(reason_code) << std::endl;
  MqttClient* mqtt = (MqttClient*)obj;
  if (reason_code == 0) {
    //正常重连成功
    mqtt->SetConnect(true);
    if (!mqtt->IsReg()) {
      mqtt->DoRegister();
    } else {
      //加载断点续传缓存文件 连接断开就加载一次
      mqtt->LoadBreakCache();
    }
  } else if (reason_code == 4) {
    //重连失败，可能KE重启，需要重新发起注册
    if (mqtt->IsReg()) {
      mqtt->SetReg(false, "");
      mqtt->Connect();  //后续开启不断重连
    }
  }
  Info("{} msg:{}, guid:{}", __FUNCTION__, mosquitto_connack_string(reason_code), mqtt->GetOption()->sGuid);
}

void MqttClient::OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  std::cout << "OnDisConnect:" << mosquitto_connack_string(reason_code) << std::endl;
  MqttClient* mqtt = (MqttClient*)obj;
  mqtt->SetConnect(false);
  // mqtt->SetReg(false, "");
  Error("{} msg:{}, guid:{}", __FUNCTION__, mosquitto_connack_string(reason_code), mqtt->GetOption()->sGuid);
}

void MqttClient::Monitor() {
  std::cout << "==========Monitor" << std::endl;
  long long int count = 0;
  while (m_run) {
    std::this_thread::sleep_for(1s);
    count++;
    // 1分钟检测一次，如果注册没响应则重新发起
    if (count % 60 == 0) {
      std::cout << "==========Monitor2" << std::endl;
      if (IsConnect() && !IsReg()) {
        Info("{} Monitor2 try DoRegister", __FUNCTION__);
        std::cout << "===========Monitor2 try DoRegister" << std::endl;
        DoRegister();
      }
    }
  }
}

void MqttClient::SleepCheck() {
  /*   if (m_queueResource.size() == 0 && m_queueSpotValue.size() == 0) {
      std::cout << "no data need handle, sleep 10ms" << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    } */
  std::this_thread::sleep_for(std::chrono::milliseconds(10));  //原来的xnorth也是沉睡10ms
}

std::string MqttClient::GetConnectStatus() {
  std::lock_guard<std::mutex> lock(m_muOther);
  if (m_isConnect && m_isRegister && m_run) {
    return "SERVING";
  }
  return "NOT_SERVING";
}

void MqttClient::DoSubscribe() {
  std::cout << "DoSubscribe" << std::endl;
  Info("{} guid:{}", __FUNCTION__, m_option->sGuid);
  //订阅下行设置数据
  int rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubSetSpotValue + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_str//Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_subscribe //Error, //Info:{}", mosquitto_strerror(rc));
  }
  //订阅下行拉取测点信息
  rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubGetResource + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_str//Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_subscribe //Error, //Info:{}", mosquitto_strerror(rc));
  }
}

void MqttClient::DoRegister() {
  std::cout << "MqttClient::DoRegister" << std::endl;
  Info("{} guid:{}", __FUNCTION__, m_option->sGuid);
  //设置账号密码
  if (mosquitto_username_pw_set(m_mosq, m_option->sName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("{} mosquitto_username_pw_set failed, guid:{}, ip:{}", __FUNCTION__, m_option->sGuid, m_option->sIp);
  }

  int rc = mosquitto_subscribe(m_mosq, NULL, m_topicPubReg.c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_str//Error:" << mosquitto_strerror(rc) << std::endl;
    Error("{} mosquitto_subscribe //Error, //Info:{}", mosquitto_strerror(rc));
  }
}

void MqttClient::OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos) {
  std::cout << "OnSubscribe" << std::endl;
  bool have_subscription = false;

  for (int i = 0; i < qos_count; i++) {
    if (granted_qos[i] <= 2) {
      have_subscription = true;
    }
  }
  if (have_subscription == false) {
    Error("{}, //Error: All subscriptions rejected", __FUNCTION__);
  }
}

void MqttClient::OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg) {
  std::cout << "OnMessage,topic:" << msg->topic << " qos:" << msg->qos << std::endl;
  MqttClient* mqtt = (MqttClient*)obj;
  Info("{}, topic:{}, qos:{}, guid:{}", __FUNCTION__, msg->topic, msg->qos, mqtt->GetOption()->sGuid);
  //注册回调
  if (strncmp(msg->topic, mqtt->m_topicPubReg.c_str(), mqtt->m_topicPubReg.size()) == 0) {
    RegisterResponse reg;
    reg.ParseFromArray(msg->payload, msg->payloadlen);
    std::string token = reg.token();
    std::cout << "==================token:" << token << std::endl;
    Info("{}, guid:{}, token:{}", mqtt->GetOption()->sGuid, token);
    //设置token
    mqtt->SetReg(true, token);
    //断开连接 备注：看下是否有阻塞
    // mosquitto_disconnect(mqtt->GetMos());
    //重设账号密码
    mosquitto_username_pw_set(mqtt->GetMos(), token.c_str(), mqtt->m_option->sPassword.c_str());
    //重新连接 到这里为止，认为注册成功，等待推送数据
    int rc = mosquitto_reconnect_async(mqtt->GetMos());
    if (rc != MOSQ_ERR_SUCCESS) {
      std::cout << "mosquitto_connect //Error" << std::endl;
      Error("{}, mosquitto_connect_async //Error, //Info:{}", __FUNCTION__, mosquitto_strerror(rc));
    }
    //通知推送全量测点信息
    MqttCenter::GetInstance().NotifyXwebPushResource(mqtt);
    //订阅下行数据
    mqtt->DoSubscribe();
    //注册成功也加载一次缓存
    mqtt->LoadBreakCache();
  }
  //下行设置测点值
  else if (strncmp(msg->topic, mqtt->m_topicSubSetSpotValue.c_str(), mqtt->m_topicSubSetSpotValue.size()) == 0) {
    Valpkg vp;
    vp.ParseFromArray(msg->payload, msg->payloadlen);
    auto resource_id = vp.resource_id();
    auto value = vp.value();
    auto msgID = std::string(msg->topic + mqtt->m_topicSubSetSpotValue.size());

    Info("{}, resource_id:{}, value:{}, guid:{}", resource_id, value, mqtt->m_option->sGuid);
    std::cout << "===========resource_id:" << resource_id << " value:" << value << std::endl;
    std::string pubTopic = "";
    //设置值
    int rc = MqttCenter::GetInstance().Control(resource_id, value);
    if (rc == 0) {
      std::cout << "======OK" << std::endl;
      pubTopic = mqtt->m_topicPubSetSpotValue + msgID + "/OK";
    } else {
      std::cout << "======bu-OK" << std::endl;
      pubTopic = mqtt->m_topicPubSetSpotValue + msgID + "/FAIL";
    }
    mqtt->PushToServer("", pubTopic, 0, 0);
    //回调
    // mqtt->PushRespTopic(pubTopic);
  }
  //下行获取测点信息
  else if (strncmp(msg->topic, mqtt->m_topicSubGetResource.c_str(), mqtt->m_topicSubGetResource.size()) == 0) {
    std::string topGetResource = msg->topic;
    std::string req = "request";
    topGetResource = topGetResource.replace(topGetResource.find("request"), req.size(), "response");
    topGetResource += "/OK";
    //调用获取测点信息接口
    MqttCenter::GetInstance().NotifyXwebPushResource(mqtt);
    //回调
    // mqtt->PushRespTopic(topGetResource);
    mqtt->PushToServer("", topGetResource, 0, 0);
    std::cout << "============topGetResource:" << topGetResource << std::endl;
  } else {
    std::cout << "unknow topic" << std::endl;
    Error("{} unknow topic:{}", msg->topic);
  }
}

void MqttClient::OnPublish(struct mosquitto* mosq, void* obj, int mid) { std::cout << "OnPublish" << std::endl; }

void MqttClient::PushResource(const std::string& resource) {
  // std::cout << "MqttClient::PushResource" << std::endl;
  std::lock_guard<std::mutex> lock(m_muResource);
  m_queueResource.emplace(resource);
  m_resourceSize += resource.size();
}

void MqttClient::PushValue(const std::string& spotvalue, const std::string& resource_id, int status, int time) {
  //如果周期变化推送
  if (m_option->needTimingPush) {
    if (!NeedPushSpotValue(spotvalue, resource_id, status, time)) {
      // std::cout << "same data" << std::endl;
      return;
    }
  }
  std::lock_guard<std::mutex> lock(m_muSpotValue);
  m_queueSpotValue.emplace(spotvalue);
  m_spotValueSize += spotvalue.size();
}

void MqttClient::PushValue(const std::string& spotvalue, std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  if (m_option->needTimingPush) {
    if (!NeedPushSpotValue(header, body)) return;
  }

  //待自测验证
  std::lock_guard<std::mutex> lock(m_muSpotValue);
  m_queueSpotValue.emplace(spotvalue);
  m_spotValueSize += spotvalue.size();
}

bool MqttClient::NeedPushSpotValue(const std::string& spotvalue, const std::string& resource_id, int status, int time) {
  // std::cout << "NeedPushSpotValue" << std::endl;
  uint64 t = time;
  std::string id = resource_id;
  int s = status;
  if (IsConnect() && IsReg()) {
    s = s << 2 | 1;
  } else {
    s = s << 2 | 0;
  }
  auto rec = m_mapTimingpush.find(id);
  if (rec == m_mapTimingpush.end()) {
    m_mapTimingpush[id] = make_pair(t, s);
    std::lock_guard<std::mutex> guard(m_muSpotValue);
    std::cout << "=============need push3=================" << std::endl;
    return true;
  } else if (t - rec->second.first >= m_option->iPushInterval * 60 || s != rec->second.second) {
    rec->second.first = t;
    rec->second.second = s;
    std::cout << "=============need push2=================" << std::endl;
    return true;
  } else {
    // Debugf("{} Time no need to push", __FUNCTION__);
    // std::cout << "====Push3" << std::endl;
  }
  return false;
}

bool MqttClient::NeedPushSpotValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  for (auto spot : (*body)) {
    int s = spot.status;
    std::string v = spot.value;
    if (IsConnect() && IsReg()) {
      s = s << 2 | 1;
    } else {
      s = s << 2 | 0;
    }
    auto iter = m_mapTimingpush2.find(spot.resource_id);
    if (iter == m_mapTimingpush2.end()) {
      m_mapTimingpush2[spot.resource_id] = make_tuple(s, spot.value, spot.timestamp);
      std::lock_guard<std::mutex> guard(m_muSpotValue);
      std::cout << "=============need push3=================" << std::endl;
      return true;
    } else if (spot.timestamp - std::get<2>(iter->second) >= m_option->iPushInterval * 60 || s != std::get<0>(iter->second) ||
               spot.value != std::get<1>(iter->second)) {
      //时间周期到了，状态变了，值变了都推送
      std::get<0>(iter->second) = s;
      std::get<1>(iter->second) = spot.value;
      std::get<2>(iter->second) = spot.timestamp;
      std::cout << "=============need push2=================" << std::endl;
      return true;
    } else {
      // Debugf("{} Time no need to push", __FUNCTION__);
      // std::cout << "====Push3" << std::endl;
    }
    return false;
  }
}

void MqttClient::ProccessResource() {
  if (m_queueResource.empty()) {
    // Debugf("{} m_queueResource empty return", __FUNCTION__);
    // std::cout << "m_queueResource empty" << std::endl;
    return;
  }

  while (!m_queueResource.empty()) {
    // std::cout << "====================MqttClient::ProccessResource=========================" << std::endl;
    bool isEOF = false;
    std::string sPayload = "";
    {
      std::lock_guard<std::mutex> guard(m_muResource);
      while (!m_queueResource.empty()) {
        string msg = m_queueResource.front();
        m_queueResource.pop();
        int len = msg.size();
        m_resourceSize -= len;
        auto index = msg.find("@EOF");
        if (index != string::npos) {
          Error("catch ResourceEOF");
          //如果遇到表示结束的Resource节点，则完成前面节点发送后向上发送结束标志
          int totalLen = atoi(msg.substr(4).c_str());
          isEOF = true;
          std::cout << "=============catch ResourceEOF,totalLen:" << totalLen << std::endl;
          if (m_allResourceSize != totalLen) {
            Error("IP:{} Send resource len:{} Recv resource len:{}", m_option->sIp.c_str(), totalLen, m_allResourceSize);
            // std::cout << "=========m_allResourceSize != totalLen" << m_allResourceSize << ":" << totalLen << std::endl;
          }
          break;
        }
        m_allResourceSize += len;
        sPayload += msg;
      }
    }
    if (sPayload != "") {
      // Debugf("pushResource sResourceTopic = {}", m_topicPubResource.c_str());
      bool ret = PushToServer(sPayload, m_topicPubResource, 1, 0);
      if (!ret) {
        Error("sGuid:{} ,PushToServer Failed", m_option->sGuid.c_str());
        std::cout << "===PushToServer Failed" << std::endl;
      }
    }

    //发送Resource结束标志
    if (isEOF) {
      std::cout << "============================push resource end size:=====================:" << m_allResourceSize << std::endl;
      string sEOFTopic = m_topicPubResource + "/EOF";
      Info("{} push resource end, guid:{}, topic:{}", m_option->sGuid, sEOFTopic.c_str());
      PushToServer("", sEOFTopic, 0, 0);
    }
  }
}

void MqttClient::ProccessSpotValue() {
  if (m_queueSpotValue.empty()) {
    Debug("{} m_queueSpotValue empty return", __FUNCTION__);
    // std::cout << "m_queueSpotValue empty" << std::endl;
    return;
  }

  //处理策略：根据缓存数据的大小进行处理，只要有数据就进行处理
  while (m_queueSpotValue.size() > 0 && m_run) {
    auto curTime = std::chrono::steady_clock::now();
    auto dataDuration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastSpotValueProcTime);
    if (m_spotValueSize * 2 < MQTT_MAX_VALUE_LIST_SIZE) {
      int iCount = 0;
      if (IsConnect() && m_option->needBreakCache) {
        iCount = 60;  //未达到大小,1分钟存一次文件
      } else {
        iCount = 2;
      }
      if (dataDuration.count() < iCount) {
        break;
      }
    }

    m_lastSpotValueProcTime = curTime;
    string sPayload = "";
    {
      std::lock_guard<std::mutex> guard(m_muSpotValue);
      int i_sendcount = 0;
      while (!m_queueSpotValue.empty() && i_sendcount < 100 && m_run) {
        sPayload += m_queueSpotValue.front();
        m_spotValueSize -= m_queueSpotValue.front().size();
        m_queueSpotValue.pop();
        ++i_sendcount;
      }
    }

    if (IsConnect() && IsReg()) {
      bool bRet = false;
      bRet = PushToServer(sPayload, m_topicPubSpotValue, 1, 0);
      if (!bRet) {
        //发送失败，判断为离线
        if (m_option->needBreakCache) {
          WriteBreakCache(sPayload.c_str(), sPayload.size());
        }
        return;
      }
    } else if (m_option->needBreakCache) {
      WriteBreakCache(sPayload.c_str(), sPayload.size());
    }
  }
}

void MqttClient::PreccessRespTopic() {
  while (!m_queueRespTopic.empty() && m_run) {
    std::lock_guard<std::mutex> guard(m_muRespTopic);
    string resTopic = m_queueRespTopic.front();
    m_queueRespTopic.pop();
    PushToServer("", resTopic, 0, 0);
    std::cout << "==========PreccessRespTopic: " << resTopic << std::endl;
  }
}

void MqttClient::ClearResource() {
  m_allResourceSize = 0;
  std::string sClearTopic = m_topicPubResource + "/Xdr-Resource-Full-Dose";
  Info("ClearResource push topic:{}", sClearTopic.c_str());
  PushToServer("", sClearTopic, 0, 0);
}

void MqttClient::PushRespTopic(const std::string& respTopic) {
  Info("{} guid:{}, topic:{}", __FUNCTION__, m_option->sGuid, respTopic.c_str());
  std::lock_guard<std::mutex> guard(m_muRespTopic);
  m_queueRespTopic.push(respTopic);
}

void MqttClient::AdjustCacheSize() {
  //内存队列过长，清除队列
  //测点值缓存
  if (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE && m_queueSpotValue.size() > 100) {
    std::lock_guard<std::mutex> guard(m_muSpotValue);
    Error("sIP:{} ,m_queueSpotValue is full! size={} pop front.", m_option->sIp, m_spotValueSize);
    std::cout << "======================m_queueSpotValue is full! size:" << m_spotValueSize << std::endl;
    while (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE * 0.8) {
      m_spotValueSize -= m_queueSpotValue.front().size();
      if (!m_queueSpotValue.empty()) {
        m_queueSpotValue.pop();
      }
    }
  }

  //测点信息缓存
  if (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE && m_queueResource.size() > 100) {
    std::lock_guard<std::mutex> guard(m_muResource);
    Error("sIP:{} ,m_queueResource is full! size={} pop front.", m_option->sIp, m_resourceSize);
    std::cout << "=====================m_queueResource is full! size:" << m_resourceSize << std::endl;
    while (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE * 0.8) {
      m_resourceSize -= m_queueResource.front().size();
      if (!m_queueResource.empty()) {
        m_queueResource.pop();
      }
    }
  }
  //清除过期的持久化数据
  auto curTime = std::chrono::steady_clock::now();
  static auto timeLastClean = std::chrono::steady_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::seconds>(curTime - timeLastClean);
  if (duration.count() > 300) {  // 300s
    CleanBreakCache();
    timeLastClean = std::chrono::steady_clock::now();
  }
}

void MqttClient::WriteBreakCache(const char* data, int len) {
  std::cout << "WriteBreakCache1 len:" << len << std::endl;
  // return;
  Info("{}, guid:{}, len={}", __FUNCTION__, m_option->sGuid, len);

  if (!CanAccess(m_breakCacheDir)) {
    mkdir(m_breakCacheDir);
  }

  uint32_t date_code = static_cast<int32_t>(NorthUtil::GetSystemTimeCount() / 3600);
  std::string filename = m_breakCacheDir + "/value_" + to_string(date_code);
  OSFile file;
  int dataLen = len + sizeof(int);
  char* tempBuff = new char[dataLen + 1];
  memset(tempBuff, 0, dataLen + 1);
  memcpy(tempBuff, &len, sizeof(int));
  memcpy(tempBuff + sizeof(int), data, len);
  if (!CanAccess(filename)) {
    file.OpenNew(filename.c_str());
  } else {
    file.OpenAdd(filename.c_str());
  }
  file.Write(tempBuff, dataLen);
  file.Sync();
  file.Close();
  delete tempBuff;
  Info("{} end, guid:{}", __FUNCTION__, m_option->sGuid);
  std::cout << "WriteBreakCache2 filename:" << filename << std::endl;
}

void MqttClient::ReadBreakCache() {
  std::cout << "ReadBreakCache:" << std::endl;
  Info("{} begin", __FUNCTION__);
  if (m_option->needBreakCache == false || !CanAccess(m_breakCacheDir)) {
    return;
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //优先等测点重传

  while (!m_queueSpotValue.empty()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));  //优先等测点重传
    continue;
  }

  char* tempBuff = nullptr;
  vector<string> sub_dirs;
  ScanDir(m_breakCacheDir.c_str(), sub_dirs);
  for (string& value_dir : sub_dirs) {
    if (m_run == false || IsConnect() == false) {
      Error("{} disconnect or !m_bRun", __FUNCTION__);
      // std::cout << "=======ScanDir1" << std::endl;
      break;
    }
    if (value_dir.find("value_") == string::npos) {
      Error("ReadBreakCache value_dir //Error. {}", value_dir.c_str());
      // std::cout << "=======ScanDir2" << std::endl;
      continue;
    }

    MemMapFile file;
    if (!file.Open(value_dir.c_str(), false)) {
      Error("ReadBreakCache file open //Error. {}", value_dir.c_str());
      // std::cout << "=======ScanDir3" << std::endl;
      continue;
    }
    int file_size = file.FileSize();
    if (file_size <= sizeof(int)) {
      Error("ReadBreakCache file file_size //Error. {}", file_size);
      // std::cout << "=======ScanDir4" << std::endl;
      continue;
    }
    uint8_t* pFileBase = file.GetBaseAddr();
    if (pFileBase == nullptr) {
      Error("ReadBreakCache file GetBaseAddr //Error. {}", value_dir.c_str());
      // std::cout << "=======ScanDir5" << std::endl;
      continue;
    }
    int file_offset = 0;

    int buffLen = 0;
    int ErrorCount = 0;
    while (true) {
      if (m_run == false || IsConnect() == false) {
        Error("ReadBreakCache disconnect or !m_bRun");
        std::cout << "=======ScanDir6" << std::endl;
        if (tempBuff) delete[] tempBuff;
        file.Close();
        return;
      }
      if (file_offset >= file_size) {
        Errorf("ReadBreakCache value_dir read end. {}  file_offset:{}  file_size={}", value_dir.c_str(), file_offset, file_size);
        std::cout << "=======ScanDir7" << std::endl;
        break;
      }
      int dataSize;
      std::cout << "=======ScanDir8" << std::endl;
      Info("{} size int %u datesize: {} file_offset: {}", __FUNCTION__, sizeof(int), dataSize, file_offset);
      memcpy((void*)&dataSize, pFileBase + file_offset, sizeof(int));
      Info("{} datesize: {}", __FUNCTION__, dataSize);
      file_offset += sizeof(int);
      if (dataSize <= 0 || dataSize > 1048576) {
        Error("ReadBreakCache value_dir read Error. {}  dataSize:{}  file_size={}", value_dir.c_str(), dataSize, file_size);
        break;
      }
      if (buffLen < dataSize) {
        if (tempBuff != nullptr) {
          delete[] tempBuff;
          tempBuff = nullptr;
          buffLen = 0;
        }
        try {
          tempBuff = new char[dataSize];
          buffLen = dataSize;
        } catch (...) {
          Error("SearchRecData buf_decompress new fail");
          break;
        }
      }

      memcpy(tempBuff, pFileBase + file_offset, dataSize);
      if (PushToServer(tempBuff, dataSize, m_topicPubHistory, 1, 0)) {
        ErrorCount = 0;
      } else {
        ErrorCount++;
      }

      if (ErrorCount > 5) {
        Error("ReadBreakCache error Count > 5 break Thread.");
        std::cout << "=======ScanDir9" << std::endl;
        if (tempBuff) delete[] tempBuff;
        file.Close();
        return;
      }
      file_offset += dataSize;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    file.Close();
    FileTool::RemoveFile(value_dir.c_str());
  }

  if (tempBuff) {
    delete[] tempBuff;
  }
  Info("{} end", __FUNCTION__);
}

void MqttClient::CleanBreakCache() {
  string sCmd = "find " + m_breakCacheDir + " -mmin +" + to_string(int(m_option->dMaxCache * 60 * 24)) + R"( -name "value_*" -exec rm -rf {} \;)";
  int rtn = system(sCmd.c_str());
  Info("{} sGuid:{} ,system rtn = {} : {} ", __FUNCTION__, m_option->sGuid.c_str(), rtn, sCmd.c_str());
}

bool MqttClient::PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos, const uint& retained) {
  m_pubCount++;
  if (m_pubCount % 1000 == 0) {
    Info("==>PushToServer, client:{}, topic:{}", m_option->ToString(), topic);
    std::cout << "PushToServer, client:" << m_option->ToString() << " topic:" << topic << std::endl;
  }

  if (IsConnect()) {
    if (IsReg()) {
      int rc = mosquitto_publish(m_mosq, NULL, topic.c_str(), payloadLen, payloadData, 0, false);
      if (rc == MOSQ_ERR_SUCCESS) {
        return true;
      } else {
        std::cout << "Push Error:" << mosquitto_strerror(rc) << std::endl;
        Error("{} guid:{}, mosquitto_publish //Error, //Info:{}", __FUNCTION__, m_option->sGuid, mosquitto_strerror(rc));
        std::cout << "==========Push Error:" << mosquitto_strerror(rc) << std::endl;
      }
    } else {
      Error("{} undo register Error, guid:{}", __FUNCTION__, m_option->sGuid);
      std::cout << "==============Push Error1:" << std::endl;
    }
  } else {
    Error("{} connect Error, guid:{}", __FUNCTION__, m_option->sGuid);
    std::cout << "==============Push Error2:" << std::endl;
  }
  return false;
}

bool MqttClient::PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos, const uint& retained) {
  //不处理压缩
  return PushToServer((void*)payloadData.c_str(), payloadData.length(), topic, Qos, retained);
}

void MqttClient::ClearTimTimingPushMap() { m_mapTimingpush.clear(); }

bool MqttClient::QueueSpotValueIsFull() { return m_queueSpotValueIsFull; }

void MqttClient::SetSpotValueMutex(bool isfull) {
  m_muSpotvalueIsfull.lock();
  m_queueSpotValueIsFull = isfull;
  m_muSpotvalueIsfull.unlock();
}

//获取成员变量函数
mosquitto* MqttClient::GetMos() { return m_mosq; }

bool MqttClient::IsReg() {
  std::lock_guard<std::mutex> lock(m_muOther);
  return m_isRegister;
}

bool MqttClient::IsConnect() {
  std::lock_guard<std::mutex> lock(m_muOther);
  return m_isConnect;
}

void MqttClient::SetReg(bool reg, const std::string& token) {
  std::lock_guard<std::mutex> lock(m_muOther);
  m_token = token;
  m_isRegister = reg;
}

void MqttClient::SetConnect(bool flag) {
  std::lock_guard<std::mutex> lock(m_muOther);
  m_isConnect = flag;
}

}  // namespace xboard
}  // namespace xbrother