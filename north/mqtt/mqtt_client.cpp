#include "mqtt_client.h"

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

static std::string BrkSpotSummary(const char* data, int len) {
  ValpkgBundle vb;
  if (!vb.ParseFromArray(data, len)) return "parse_fail";
  int n = vb.valpkgs_size();
  if (n == 0) return "empty";
  auto& hdr = vb.valpkgs(0);
  std::string s = "brd:" + hdr.resource_id() + " ts:" + std::to_string(hdr.timestamp())
                  + " sts:" + std::to_string(hdr.status()) + " spots:" + std::to_string(n - 1);
  // if (n > 1) {
  //   s += " [";
  //   int show = std::min(n - 1, 3);
  //   for (int i = 1; i <= show; i++) {
  //     auto& sp = vb.valpkgs(i);
  //     if (i > 1) s += ", ";
  //     s += sp.resource_id() + "=" + sp.value();
  //   }
  //   if (n - 1 > 3) s += ", ...";
  //   s += "]";
  // }
  return s;
}

MqttClient::MqttClient(std::shared_ptr<TNorthOption> option) : m_option(option) {
  m_pubCount = 0;
  m_isRegister = false;
  m_isConnect = false;
  m_run = false;
  localBreakCache = false;
  m_isNeedPushDev.store(true);
  m_PushDev.store(false);
  
  // 初始化字符串成员变量
  m_version = "";
  m_token = "";
  m_feature = "";
  m_localIp = "";
  
  // 检查 m_option 是否为空
  if (!m_option) {
    Error("MqttClient Init m_option is nullptr");
    m_breakCacheDir = "/opt/data/breakCache/default";
  } else {
    m_breakCacheDir = "/media/mmcblk0p1/breakCache/" + m_option->sId;
    if (!NorthUtil::CheckTF() && System::GetMachineType() == "RBC02-PRO") {
      m_breakCacheDir = "/opt/data/breakCache/" + m_option->sId;
      localBreakCache = true;
    }
    if (NorthUtil::CheckTF() && System::GetMachineType() == "RBC02-PRO") {
      m_breakCacheDir = "/media/mmcblk1p1/breakCache/" + m_option->sId;
    }
  }

  m_mosq = nullptr;
  m_queueSpotValueIsFull = false;
  m_spotValueSize = 0;
  m_eventSize = 0;
  m_resourceSize = 0;
  m_allResourceSize = 0;
  m_timeLastClean = std::chrono::steady_clock::now();
}

MqttClient::~MqttClient() { Stop(); }

bool MqttClient::Init() {
  if (m_mosq != NULL || m_option == nullptr) return false;

  //填充topic
  InitTopic(m_option->sGuid);
  //创建
  m_mosq = mosquitto_new(m_option->sGuid.c_str(), true, this);
  if (m_mosq == NULL) {
    Error("{} mosquitto_new failed, clientOption:{}", __FUNCTION__, m_option->ToString());
    return false;
  }

  //设置回调
  mosquitto_disconnect_callback_set(m_mosq, &MqttClient::OnDisConnect);
  mosquitto_connect_callback_set(m_mosq, &MqttClient::OnConnect);
  mosquitto_publish_callback_set(m_mosq, &MqttClient::OnPublish);
  // mosquitto_subscribe_callback_set(m_mosq, &MqttClient::OnSubscribe);
  mosquitto_message_callback_set(m_mosq, &MqttClient::OnMessage);
  // mosquitto_log_callback_set(m_mosq, &MqttClient::OnLog);  // ← 调试用，生产环境注释掉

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

bool MqttClient::Connect() {
  if (IsConnect()) return true;
  SetNotifyWebDev(false);
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp == "") {
    m_localIp = NorthUtil::getLocalIp();
    Info("getLocalIp ip:{}, client id:{}", m_localIp, m_option->sId);
  }
  //得到密码
  m_option->sPassword = StringForRegister(m_localIp);

  std::string userName = "";
  if (!IsReg()) {
    userName = "register";
  } else {
    userName = m_token;
  }

  // ========== Auth Debug Logs ==========
  Info("Connect [AUTH] username:'{}',passwd:{} password_len:{}, IsReg:{}, m_token:'{}', client_id:{}",
       userName, m_option->sPassword,m_option->sPassword.length(), IsReg(), m_token, m_option->sId);

  if (mosquitto_username_pw_set(m_mosq, userName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("Connect mosquitto_username_pw_set failed, client id:{}", m_option->sId);
    return false;
  }

  //连接
  int rc = mosquitto_connect_async(m_mosq, m_option->sIp.c_str(), m_option->port, m_option->keepAlive);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("Connect mosquitto_connect_async error, erroinfo:{}", mosquitto_strerror(rc));
    return false;
  }
  Info("Connect begin, clientOption:{}", m_option->ToString());
  return true;
}

bool MqttClient::ReConnect() {
  SetNotifyWebDev(false);
  SetConnect(false);
  SetReg(false, "");
  m_localIp = NorthUtil::getLocalIpBySocket(m_option->sIp, m_option->port);
  if (m_localIp == "") {
    m_localIp = NorthUtil::getLocalIp();
  }
  //得到密码
  m_option->sPassword = StringForRegister(m_localIp);

  std::string userName = "";
  if (!IsReg()) {
    userName = "register";
  } else {
    userName = m_token;
  }

  // ========== Auth Debug Logs ==========
  Info("ReConnect [AUTH] username:'{}', password_len:{}, IsReg:{}, m_token:'{}', client_id:{}", 
       userName, m_option->sPassword.length(), IsReg(), m_token, m_option->sId);

  if (mosquitto_username_pw_set(m_mosq, userName.c_str(), m_option->sPassword.c_str()) != MOSQ_ERR_SUCCESS) {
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

bool MqttClient::DisConnect() {
  Info("{} clientOption:{}", __FUNCTION__, m_option->ToString());
  if (!IsConnect()) return true;
  int rc = mosquitto_disconnect(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("mosquitto_disconnect error, error_info:{}", mosquitto_strerror(rc));
    return false;
  }
  return true;
}

void MqttClient::LoadBreakCache() {
  Info("BrkTrace loadCache: id:{} connected:{} registered:{} dir:{}", m_option->sId, IsConnect(), IsReg(), m_breakCacheDir);
  auto func = [&]() { ReadBreakCache(); };
  thread th(func);
  th.detach();
}

void MqttClient::Start() {
  Info("Start client id:{}", m_option->sId);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_muOther);
    m_run = true;
    //运行
    m_threadRun = thread(&MqttClient::Run, this);
    // m_threadRun.detach();

    //监控
    m_threadMonitor = thread(&MqttClient::Monitor, this);
    // m_threadMonitor.detach();
  }
}

void MqttClient::Stop() {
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

void MqttClient::SetOption(std::shared_ptr<TNorthOption> option) {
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
    ClearTimTimingPushMap();
  }
}

std::shared_ptr<TNorthOption> MqttClient::GetOption() { return m_option; }

void MqttClient::Run() {
  //清理过期数据
  Info("Run client id:{}", m_option->sId);
  CleanBreakCache();

  while (m_run) {
    //没数据就沉睡
    SleepCheck();
    //调整内存大小，防止内存爆炸
    AdjustCacheSize();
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

void MqttClient::InitTopic(const std::string& SN) {
  /*业务场景
  上行：数据采集--->mqtt--->第三方
  下行：第三方--->mqtt--->数据采集
  */
  //上行注册
  m_topicPubReg = "mrpc/response/" + SN + "/xbt.v2.SouthCtrl/Register";
  //上行推送测点值
  m_topicPubSpotValue = "xlink/v1/" + SN + "/bizmod.UpSide/PushValue";
  //上行推送事件
  m_topicPubEvent = "xlink/v1/" + SN + "/bizmod.UpSide/PushEvent";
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
  m_topicSubSetEvent = "mrpc/request/" + SN + "/bizmod.DownSide/SetEvent/";
  //下行获取测点信息 回调
  m_topicPubSetEvent = "mrpc/response/" + SN + "/bizmod.DownSide/SetEvent/";
  //断点续传
  m_topicPubHistory = "xlink/v1/" + SN + "/bizmod.UpSide/PushHistoryValue";
  //下行获取全部定值组定义
  m_topicSubListSettingGroups = "mrpc/request/" + SN + "/bizmod.DownSide/ListSettingGroups/";
  m_topicPubListSettingGroups = "mrpc/response/" + SN + "/bizmod.DownSide/ListSettingGroups/";
  //下行获取某一组定值的预设
  m_topicSubGetSettingGroupPreset = "mrpc/request/" + SN + "/bizmod.DownSide/GetSettingGroupPreset/";
  m_topicPubGetSettingGroupPreset = "mrpc/response/" + SN + "/bizmod.DownSide/GetSettingGroupPreset/";
  //下行获取激活区
  m_topicSubGetEnableSettingGroupPreset = "mrpc/request/" + SN + "/bizmod.DownSide/GetEnableSettingGroupPreset/";
  m_topicPubGetEnableSettingGroupPreset = "mrpc/response/" + SN + "/bizmod.DownSide/GetEnableSettingGroupPreset/";
  //下行定值组下装
  m_topicSubBeginUpdateSettingGroupPreset = "mrpc/request/" + SN + "/bizmod.DownSide/BeginUpdateSettingGroupPreset/";
  m_topicPubBeginUpdateSettingGroupPreset = "mrpc/response/" + SN + "/bizmod.DownSide/BeginUpdateSettingGroupPreset/";
  //下行定值组整定
  m_topicSubCommitUpdateSettingGroupPreset = "mrpc/request/" + SN + "/bizmod.DownSide/CommitUpdateSettingGroupPreset/";
  m_topicPubCommitUpdateSettingGroupPreset = "mrpc/response/" + SN + "/bizmod.DownSide/CommitUpdateSettingGroupPreset/";
  //下行定值组激活
  m_topicSubEnableSettingGroupPreset = "mrpc/request/" + SN + "/bizmod.DownSide/EnableSettingGroupPreset/";
  m_topicPubEnableSettingGroupPreset = "mrpc/response/" + SN + "/bizmod.DownSide/EnableSettingGroupPreset/";
  //下行获取参数值列表
  m_topicSubListSetPoints = "mrpc/request/" + SN + "/bizmod.DownSide/ListSetpoints/";
  m_topicPubListSetPoints = "mrpc/response/" + SN + "/bizmod.DownSide/ListSetpoints/";
  //下行设置参数值列表
  m_topicSubBatchUpdateSetPoints = "mrpc/request/" + SN + "/bizmod.DownSide/BatchUpdateSetpoints/";
  m_topicPubBatchUpdateSetPoints = "mrpc/response/" + SN + "/bizmod.DownSide/BatchUpdateSetpoints/";
  //下行取代激活
  m_topicSubBatchEnableSubstitutes = "mrpc/request/" + SN + "/bizmod.DownSide/BatchEnableSubstitutes/";
  m_topicPubBatchEnableSubstitutes = "mrpc/response/" + SN + "/bizmod.DownSide/BatchEnableSubstitutes/";
  //下行取代禁用
  m_topicSubBatchDisableSubstitutes = "mrpc/request/" + SN + "/bizmod.DownSide/BatchDisableSubstitutes/";
  m_topicPubBatchDisableSubstitutes = "mrpc/response/" + SN + "/bizmod.DownSide/BatchDisableSubstitutes/";
  //下行取代更新值
  m_topicSubBatchUpdateSubstitutes = "mrpc/request/" + SN + "/bizmod.DownSide/BatchUpdateSubstitutes/";
  m_topicPubBatchUpdateSubstitutes = "mrpc/response/" + SN + "/bizmod.DownSide/BatchUpdateSubstitutes/";

}

void MqttClient::OnConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  // 空指针检查
  if (!obj) {
    Error("OnConnect: obj is NULL, reason_code:{}", reason_code);
    return;
  }
  
  MqttClient* mqtt = (MqttClient*)obj;
  
  if (!mqtt->m_option) {
    Error("OnConnect: m_option is NULL, reason_code:{}", reason_code);
    return;
  }
  
  Info("==>OnConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
       mosquitto_connack_string(reason_code));
  if (reason_code == 0) {
    //正常重连成功
    mqtt->SetConnect(true);
    
    if (!mqtt->IsReg()) {
      // Not registered: start registration
      Info("OnConnect [NOT_REG] Starting registration, client_id:{}", mqtt->GetOption()->sId);
      mqtt->DoRegister();
      
      // IMPORTANT: Do NOT call LoadBreakCache here, wait for token reconnection
      // 重要：这里不调用 LoadBreakCache，等待 token 重连成功后再调用
    } else {
      // Already registered: execute post-registration operations
      Info("OnConnect [REGISTERED] Token reconnect success, executing post-ops, m_token:'{}', client_id:{}", 
           mqtt->m_token, mqtt->GetOption()->sId);
      
      //通知推送全量测点信息
      if (!mqtt->IsPushedDev()) {
        mqtt->SetNotifyWebDev(true);
        mqtt->SetNeedPushDev(true);
        MqttCenter::GetInstance().NotifyXwebPushResource(mqtt);
        Info("OnConnect [REGISTERED] Notified to push resources, client_id:{}", mqtt->GetOption()->sId);
      }
      
      //订阅下行数据
      mqtt->DoSubscribe();
      Info("OnConnect [REGISTERED] Subscribed downstream topics, client_id:{}", mqtt->GetOption()->sId);
      
      //加载断点续传缓存文件（仅在 token 重连成功后加载）
      Info("BrkTrace reconnect trigger: id:{} needBreakCache:{}", mqtt->GetOption()->sId, mqtt->m_option->needBreakCache);
      mqtt->LoadBreakCache();
    }
  } else if (reason_code == 4 || reason_code == 5) {
    // ========== 修改：清除注册状态，重新走注册流程 ==========
    //
    // 用户反馈："注册成功后，再断开链接，走完全重联的流程（重新开始）"
    //
    // 原因：
    // 1. 服务器的 PUBACK 格式错误 (0x42 应该是 0x40)
    // 2. 使用 token 重连会持续失败 (reason_code:4 / 5)
    // 3. 重新注册可以获得新的 token
    //
    // 策略：
    // - 清除注册状态和 token
    // - 下次重连时重新走注册流程
    // - 获得新的 token
    
    Info("OnConnect [AUTH_FAILED reason_code:{}] IsReg:{}, m_token:'{}', clearing reg status for re-registration, clientOption:{}",
         reason_code, mqtt->IsReg(), mqtt->m_token, mqtt->m_option->sId);
    
    mqtt->SetReg(false, "");  // 清除注册状态和 token
    mqtt->SetNotifyWebDev(false);
    
    // mqtt->Connect();  // Commented: avoid duplicate connection, let Monitor thread handle reconnection
  }
}

void MqttClient::OnDisConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  // 空指针检查
  if (!obj) {
    Error("OnDisConnect: obj is NULL, reason_code:{}", reason_code);
    return;
  }
  
  MqttClient* mqtt = (MqttClient*)obj;
  
  if (!mqtt->m_option) {
    Error("OnDisConnect: m_option is NULL, reason_code:{}", reason_code);
    return;
  }
  
  Error("==>OnDisConnect, clientOption:{}, reason_code:{}, info:{}", mqtt->m_option->ToString(), reason_code,
        mosquitto_connack_string(reason_code));
  Info("BrkTrace disconnect: id:{} reason:{} needBreakCache:{} queueSize:{} totalBytes:{}",
       mqtt->m_option->sId, reason_code, mqtt->m_option->needBreakCache,
       mqtt->m_queueSpotValue.size(), mqtt->m_spotValueSize);
  mqtt->SetConnect(false);
  mqtt->SetNotifyWebDev(false);
  
  // ========== 修改：断开连接后清除注册状态，重新走注册流程 ==========
  // 用户反馈："注册成功后，再断开链接，走完全重联的流程（重新开始）"
  // 
  // 原因：
  // 1. 服务器的 PUBACK 格式错误 (0x42 应该是 0x40)
  // 2. 使用 token 重连会持续失败 (reason_code:4)
  // 3. 重新注册可以获得新的 token
  // 
  // 策略：
  // - 清除注册状态和 token
  // - 重新设置用户名为 "register"
  // - 下次重连时重新走注册流程
  // - 获得新的 token
  
  Info("OnDisConnect: Clearing registration status, will re-register on next connect, IsReg:{}, m_token:'{}', client_id:{}",
       mqtt->IsReg(), mqtt->m_token, mqtt->GetOption()->sId);
  
  mqtt->SetReg(false, "");  // 清除注册状态和 token
  
  // ========== 关键修复：重新设置用户名为 "register" ==========
  // mosquitto 库有自动重连机制，会使用之前设置的用户名和密码
  // 必须在这里重新设置用户名为 "register"，否则会使用旧的 token
  mqtt->m_option->sPassword = mqtt->StringForRegister(mqtt->m_localIp);
  int rc = mosquitto_username_pw_set(mqtt->GetMos(), "register", mqtt->m_option->sPassword.c_str());
  if (rc == MOSQ_ERR_SUCCESS) {
    Info("OnDisConnect: Reset username to 'register' for next reconnection, client_id:{}", mqtt->GetOption()->sId);
  } else {
    Error("OnDisConnect: Failed to reset username, error:{}, client_id:{}", mosquitto_strerror(rc), mqtt->GetOption()->sId);
  }
}

void MqttClient::Monitor() {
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
      if (IsConnect() && ((!IsNotifyWebDev()) || (GetAllResourceSize() == 0))) {
        std::this_thread::sleep_for(std::chrono::milliseconds(60000));
        if (IsPushedDev()) {
          Info("devices have been pushed, device number is {}.",
               GetAllResourceSize());
          SetNotifyWebDev(true);
          SetNeedPushDev(true);
          continue;
        }
        if (IsConnect() && ((!IsNotifyWebDev()) || (GetAllResourceSize() == 0))) {
          Info("had not notified web dev, start clearing resource in local, all resource size {}", GetAllResourceSize());
          SetNotifyWebDev(true);
          SetNeedPushDev(false);
          std::this_thread::sleep_for(std::chrono::milliseconds(30000));
          // 清空设备
          {
            std::lock_guard<std::mutex> guard(m_muResource);
            while (!m_queueResource.empty()) {
              m_queueResource.pop();
            }
          }
          SetNeedPushDev(true);
          MqttCenter::GetInstance().NotifyXwebPushResource(this);
          Info("finish to restart notify xweb to push resource");
        }
      }
    }
  }
}

void MqttClient::SleepCheck() {
  std::this_thread::sleep_for(std::chrono::milliseconds(10));  //原来的xnorth也是沉睡10ms
}

std::string MqttClient::GetConnectStatus() {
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

std::string MqttClient::StringForRegister(std::string& sLocalIp) {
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
  } else if (sHardWare == "FAU-C3000-CN") {
    sHardWare = "彩虹C02-PHX-CN";
  } else {
    Error("{} wrong hardware type, client id:{}", __FUNCTION__, m_option->sId);
  }

  RootAttributes rootAttributes;
  rootAttributes.set_device_id(m_option->sGuid);
  rootAttributes.set_name(m_option->sName);
  rootAttributes.set_system_type(int(E_SystemType::AUorGUorKE));
  rootAttributes.set_system_name("AUorGUorKE");
  rootAttributes.set_addr(sLocalIp);
  // 设置版本标识，告知 KE 支持历史数据 QoS 1
  rootAttributes.set_version("v2.0.0-qos1");
  rootAttributes.set_hardware_info(sHardWare);
  std::string sOut;
  rootAttributes.SerializeToString(&sOut);
  
  // ========== Auth Debug Logs ==========
  Info("StringForRegister [GEN_PWD] device_id:'{}', name:'{}', addr:'{}', hardware:'{}', password_len:{}, client_id:{}",
       m_option->sGuid, m_option->sName, sLocalIp, sHardWare, sOut.length(), m_option->sId);
  
  return sOut;
}

void MqttClient::PrintPubCount(const std::string& topic) {
  m_muPubCount.lock();
  m_pubCount++;
  m_muPubCount.unlock();
  if (m_pubCount % 1000 == 0) {
    Info("==>PrintPubCount:{}, client:{}, topic:{}", m_pubCount, m_option->ToString(), topic);
  }
}

void MqttClient::DoSubscribe() {
  Info("{} client id:{}", __FUNCTION__, m_option->sId);
  //订阅下行设置数据
  int rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubSetSpotValue + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  }
  //订阅下行拉取测点信息
  rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubGetResource + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  }

  //订阅下行事件确认
  rc = mosquitto_subscribe(m_mosq, NULL, (m_topicSubSetEvent + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    Error("DoSubscribe mosquitto_subscribe error, info:{}", mosquitto_strerror(rc));
  }
}

void MqttClient::RemoveBreakCacheDir() {
  std::string sCmd = "rm -rf " + m_breakCacheDir;
  int rtn = system(sCmd.c_str());
  Info("{} clientOption:{}, rtn:{}, cmd:{} ", __FUNCTION__, m_option->ToString(), rtn, sCmd);
}

void MqttClient::DoRegister() {
  Info("{} client id:{}", __FUNCTION__, m_option->sId);
  int rc = MOSQ_ERR_SUCCESS;
  
  // ========== Auth Debug Logs ==========
  Info("DoRegister [SUBSCRIBE_REG] IsReg:{}, m_token:'{}', isStandard:{}, client_id:{}", 
       IsReg(), m_token, m_option->isStandard, m_option->sId);
  
  // IMPORTANT: DoRegister should NOT call mosquitto_username_pw_set
  // Auth info already set in Connect() with username='register'
  // DoRegister only subscribes to registration response topic
  // Calling mosquitto_username_pw_set here would cause wrong username in subsequent reconnections
  
  if (!m_option->isStandard) {
    UnStandardStep();
  } else {
    rc = mosquitto_subscribe(m_mosq, NULL, m_topicPubReg.c_str(), 1);
    if (rc != MOSQ_ERR_SUCCESS) {
      Error("DoRegister mosquitto_subscribe error, info:{}, clientOption:{}", mosquitto_strerror(rc),
            m_option->ToString());
    }
  }
}
void MqttClient::UnStandardStep() {
  SetReg(true, m_option->sGuid.c_str());
  SetNeedPushDev(true);
  MqttCenter::GetInstance().NotifyXwebPushResource(this);
  DoSubscribe();
  //注册成功也加载一次缓存
  LoadBreakCache();
}

void MqttClient::OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos) {
  MqttClient* mqtt = (MqttClient*)obj;
  Info("==>OnSubscribe, client_id:{}", mqtt->m_option->sId);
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

void MqttClient::OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg) {
  if (!obj) {
    Error("OnMessage: obj is NULL");
    return;
  }
  if (!msg) {
    Error("OnMessage: msg is NULL");
    return;
  }
  MqttClient* mqtt = (MqttClient*)obj;
  if (!mqtt->m_option) {
    Error("OnMessage: m_option is NULL");
    return;
  }
  if (!mqtt->m_mosq) {
    Error("OnMessage: m_mosq is NULL, client_id:{}", mqtt->m_option->sId);
    return;
  }
  if (!msg->topic) {
    Error("OnMessage: msg->topic is NULL, client_id:{}", mqtt->m_option->sId);
    return;
  }
  Info("==>OnMessage, topic:{}, qos:{}, client_id:{}", msg->topic, msg->qos, mqtt->m_option->sId);
  //注册回调
  if (strncmp(msg->topic, mqtt->m_topicPubReg.c_str(), mqtt->m_topicPubReg.size()) == 0) {
    RegisterResponse reg;
    reg.ParseFromArray(msg->payload, msg->payloadlen);
    std::string token = reg.token();
    mqtt->SetVersion(reg.version());
    
    // 保存 KE 返回的 feature 标识，用于判断是否支持标准 QoS 1
    mqtt->m_feature = reg.feature();
    Info("OnMessage [REG_SUCCESS] client_id:{}, token:{}, version:{}, feature:'{}'", 
         mqtt->m_option->sId, token, reg.version(), mqtt->m_feature);
    //设置token
    mqtt->SetReg(true, token);
    
    // ========== Auth Debug Logs ==========
    Info("OnMessage [UPDATE_AUTH] Preparing token reconnect, username:'{}', password_len:{}, client_id:{}", 
         token, mqtt->m_option->sPassword.length(), mqtt->GetOption()->sId);
    
    //重设账号密码（使用 RootAttributes）
    Info("OnMessage [STEP1] Calling mosquitto_username_pw_set, username:'{}', client_id:{}", token, mqtt->GetOption()->sId);
    int rc_pw = mosquitto_username_pw_set(mqtt->GetMos(), token.c_str(), mqtt->m_option->sPassword.c_str());
    Info("OnMessage [STEP2] mosquitto_username_pw_set returned, rc_pw:{}, client_id:{}", rc_pw, mqtt->GetOption()->sId);
    if (rc_pw != MOSQ_ERR_SUCCESS) {
      Error("OnMessage mosquitto_username_pw_set failed, error:{}, client_id:{}", 
            mosquitto_strerror(rc_pw), mqtt->GetOption()->sId);
    } else {
      Info("OnMessage mosquitto_username_pw_set success, username:'{}', client_id:{}", 
           token, mqtt->GetOption()->sId);
    }
    
    // ========== CRITICAL FIX: Do NOT call mosquitto_disconnect() ==========
    // 
    // Previous code called mosquitto_disconnect() here, which caused:
    // 1. FIN packet sent to TCP queue
    // 2. mosquitto_reconnect_async() immediately creates new connection
    // 3. Old connection's FIN packet may affect new connection
    // 4. New connection gets closed unexpectedly
    //
    // Solution: Let mosquitto library handle connection switching internally
    // by directly calling reconnect_async() without explicit disconnect.
    //
    // Info("OnMessage [STEP3] Preparing to disconnect, client_id:{}", mqtt->GetOption()->sId);
    // int rc_disc = mosquitto_disconnect(mqtt->GetMos());  // ← REMOVED
    // Info("OnMessage [STEP4] mosquitto_disconnect returned, rc_disc:{}, client_id:{}", rc_disc, mqtt->GetOption()->sId);
    // if (rc_disc != MOSQ_ERR_SUCCESS) {
    //   Error("OnMessage mosquitto_disconnect failed, error:{}, client_id:{}", 
    //         mosquitto_strerror(rc_disc), mqtt->GetOption()->sId);
    // }
    
    // Reconnect with new credentials - let mosquitto handle connection switching
    Info("OnMessage [STEP3] Reconnecting with new credentials (no explicit disconnect), client_id:{}", mqtt->GetOption()->sId);
    int rc = mosquitto_reconnect_async(mqtt->GetMos());
    Info("OnMessage [STEP4] mosquitto_reconnect_async returned, rc:{}, client_id:{}", rc, mqtt->GetOption()->sId);
    if (rc != MOSQ_ERR_SUCCESS) {
      Error("OnMessage mosquitto_reconnect_async error, info:{}", mosquitto_strerror(rc));
    } else {
      Info("OnMessage mosquitto_reconnect_async success, waiting for OnConnect callback, client_id:{}", mqtt->GetOption()->sId);
    }
    
    // IMPORTANT: Subsequent operations (DoSubscribe, LoadBreakCache, NotifyXwebPushResource)
    // moved to OnConnect callback to ensure they execute after connection success
  }
  //下行设置测点值
  else if (strncmp(msg->topic, mqtt->m_topicSubSetSpotValue.c_str(), mqtt->m_topicSubSetSpotValue.size()) == 0) {
    Valpkg vp;
    vp.ParseFromArray(msg->payload, msg->payloadlen);
    auto resource_id = vp.resource_id();
    auto value = vp.value();
    auto msgID = std::string(msg->topic + mqtt->m_topicSubSetSpotValue.size());

    Info("OnMessage resource_id:{}, value:{}, client id:{}", resource_id, value, mqtt->m_option->sId);
    std::string pubTopic = "";
    //设置值
    int rc = MqttCenter::GetInstance().Control(resource_id, value);
    if (rc == 0) {
      pubTopic = mqtt->m_topicPubSetSpotValue + msgID + "/OK";
    } else {
      Error("OnMessage Control failed, resource_id:{}, clientOption:{}", resource_id, mqtt->m_option->ToString());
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
    mqtt->SetPushedDev(false);
    mqtt->SetNotifyWebDev(true);
    mqtt->SetNeedPushDev(true);
    MqttCenter::GetInstance().NotifyXwebPushResource(mqtt);
    //回调
    // mqtt->PushRespTopic(topGetResource);
    mqtt->PushToServer("", topGetResource, 0, 0);
  }
  //下行获取所有定值组定义
  else if (strncmp(msg->topic, mqtt->m_topicSubListSettingGroups.c_str(), mqtt->m_topicSubListSettingGroups.size()) == 0) {
    ListSettingGroupsRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubListSettingGroups.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    std::string requestPackage = packageParam(boardID, "ListSettingGroups", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage ListSettingGroups failed: {}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubListSettingGroups + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubListSettingGroups + msgID + "/OK";
    ListSettingGroupsResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行获取某个定值组的预设
  else if (strncmp(msg->topic, mqtt->m_topicSubGetSettingGroupPreset.c_str(), mqtt->m_topicSubGetSettingGroupPreset.size()) == 0) {
    GetSettingGroupPresetRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubGetSettingGroupPreset.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "GetSettingGroupPreset", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage GetSettingGroupPreset failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubGetSettingGroupPreset + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubGetSettingGroupPreset + msgID + "/OK";
    SettingGroupPreset response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行获取激活区
  else if (strncmp(msg->topic, mqtt->m_topicSubGetEnableSettingGroupPreset.c_str(), mqtt->m_topicSubGetEnableSettingGroupPreset.size()) == 0) {
    GetEnableSettingGroupPresetRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubGetEnableSettingGroupPreset.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "GetEnableSettingGroupPreset", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage GetSettingGroupPreset failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubGetEnableSettingGroupPreset + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubGetEnableSettingGroupPreset + msgID + "/OK";
    GetEnableSettingGroupPresetResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行定值组下装
  else if (strncmp(msg->topic, mqtt->m_topicSubBeginUpdateSettingGroupPreset.c_str(), mqtt->m_topicSubBeginUpdateSettingGroupPreset.size()) == 0) {
    BeginUpdateSettingGroupPresetRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubBeginUpdateSettingGroupPreset.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "BeginUpdateSettingGroupPreset", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage BeginUpdateSettingGroupPreset failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubBeginUpdateSettingGroupPreset + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubBeginUpdateSettingGroupPreset + msgID + "/OK";

    BeginUpdateSettingGroupPresetResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行定值组整定
  else if (strncmp(msg->topic, mqtt->m_topicSubCommitUpdateSettingGroupPreset.c_str(), mqtt->m_topicSubCommitUpdateSettingGroupPreset.size()) == 0) {
    CommitUpdateSettingGroupPresetRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubCommitUpdateSettingGroupPreset.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "CommitUpdateSettingGroupPreset", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage BeginUpdateSettingGroupPreset failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubCommitUpdateSettingGroupPreset + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubCommitUpdateSettingGroupPreset + msgID + "/OK";
    mqtt->PushToServer("", pubTopic, 0, 0);
  }
  //下行定值组激活
  else if (strncmp(msg->topic, mqtt->m_topicSubEnableSettingGroupPreset.c_str(), mqtt->m_topicSubEnableSettingGroupPreset.size()) == 0) {
    EnableSettingGroupPresetRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubEnableSettingGroupPreset.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "EnableSettingGroupPreset", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage BeginUpdateSettingGroupPreset failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubEnableSettingGroupPreset + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubEnableSettingGroupPreset + msgID + "/OK";
    mqtt->PushToServer("", pubTopic, 0, 0);
  }
  //下行获取参数值列表
  else if (strncmp(msg->topic, mqtt->m_topicSubListSetPoints.c_str(), mqtt->m_topicSubListSetPoints.size()) == 0) {
    ListSetpointsRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubListSetPoints.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "ListSetPoints", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage ListSetPoints failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubListSetPoints + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubListSetPoints + msgID + "/OK";
    ListSetpointsResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行设置参数值列表
  else if (strncmp(msg->topic, mqtt->m_topicSubBatchUpdateSetPoints.c_str(), mqtt->m_topicSubBatchUpdateSetPoints.size()) == 0) {
    BatchUpdateSetpointsRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string boardID = request.name().data();
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubBatchUpdateSetPoints.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam(boardID, "BatchUpdateSetPoints", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage BatchUpdateSetPoints failed:{}, boardID:{}, clientOption:{}", res, boardID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubBatchUpdateSetPoints + msgID + "/" + getErrMsg(res);
    } else
      pubTopic = mqtt->m_topicPubBatchUpdateSetPoints + msgID + "/OK";
    BatchUpdateSetpointsResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行事件确认
  else if (strncmp(msg->topic, mqtt->m_topicSubSetEvent.c_str(), mqtt->m_topicSubSetEvent.size()) == 0) {
    EventConfirmReq confir;

    confir.ParseFromArray(msg->payload, msg->payloadlen);
    auto eventID = confir.event_id();
    auto type = "1";
    auto msgID = std::string(msg->topic + mqtt->m_topicSubSetEvent.size());

    Info("OnMessage eventID:{}, type:{}, client id:{}", eventID, type, mqtt->m_option->sId);
    std::string pubTopic = "";
    //设置值
    int rc = MqttCenter::GetInstance().EventConfir(eventID, type);
    if (rc == 0) {
      pubTopic = mqtt->m_topicPubSetEvent + msgID + "/OK";
    } else {
      Error("OnMessage Control failed, evenID:{}, clientOption:{}", eventID, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubSetEvent + msgID + "/FAIL";
    }
    mqtt->PushToServer("", pubTopic, 0, 0);
  }
  //下行取代激活
  else if (strncmp(msg->topic, mqtt->m_topicSubBatchEnableSubstitutes.c_str(), mqtt->m_topicSubBatchEnableSubstitutes.size()) == 0) {
    BatchEnableSubstitutesRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubBatchEnableSubstitutes.size());
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam("collect", "BatchEnableSubstitutes", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    std::string pubTopic = "";
    if (res != SUCCESS_X) {
      Error("OnMessage BatchEnableSubstitutes failed:{}, clientOption:{}", res, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubBatchEnableSubstitutes + msgID + "/" + getErrMsg(res);
    } else {
      pubTopic = mqtt->m_topicPubBatchEnableSubstitutes + msgID + "/OK";
    }

    mqtt->PushToServer("", pubTopic, 0, 0);
  }
  //下行取代更新值
  else if (strncmp(msg->topic, mqtt->m_topicSubBatchUpdateSubstitutes.c_str(), mqtt->m_topicSubBatchUpdateSubstitutes.size()) == 0) {
    BatchUpdateSubstitutesRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubBatchUpdateSubstitutes.size());
    std::string pubTopic = "";
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam("collect", "BatchUpdateSubstitutes", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    if (res != SUCCESS_X) {
      Error("OnMessage BeginUpdateSettingGroupPreset failed:{}, clientOption:{}", res, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubBatchUpdateSubstitutes + msgID + "/" + getErrMsg(res);
    } else {
      pubTopic = mqtt->m_topicPubBatchUpdateSubstitutes + msgID + "/OK";
      responseJson = requestJson;
    }

    BatchUpdateSubstitutesResponse response;
    google::protobuf::StringPiece sp(responseJson);
    google::protobuf::util::JsonStringToMessage(sp, &response);
    std::string responseBuff;
    response.SerializePartialToString(&responseBuff);
    mqtt->PushToServer(responseBuff, pubTopic, 0, 0);
  }
  //下行取代禁用
  else if (strncmp(msg->topic, mqtt->m_topicSubBatchDisableSubstitutes.c_str(), mqtt->m_topicSubBatchDisableSubstitutes.size()) == 0) {
    BatchDisableSubstitutesRequest request;
    request.ParseFromArray(msg->payload, msg->payloadlen);
    std::string msgID = std::string(msg->topic + mqtt->m_topicSubBatchDisableSubstitutes.size());
    //构造Json字符串
    std::string requestJson;
    std::string responseJson;
    google::protobuf::util::JsonOptions jsop;
    jsop.always_print_primitive_fields = true;
    MessageToJsonString(request, &requestJson, jsop);
    //调用回调
    std::string requestPackage = packageParam("collect", "BatchDisableSubstitutes", requestJson);
    int res = MqttCenter::GetInstance().AdvancedExecutor(requestPackage, responseJson);
    std::string pubTopic = "";
    if (res != SUCCESS_X) {
      Error("OnMessage BatchDisableSubstitutes failed:{}, clientOption:{}", res, mqtt->m_option->ToString());
      pubTopic = mqtt->m_topicPubBatchDisableSubstitutes + msgID + "/" + getErrMsg(res);
    } else {
      pubTopic = mqtt->m_topicPubBatchDisableSubstitutes + msgID + "/OK";
    }

    mqtt->PushToServer("", pubTopic, 0, 0);
  }  else {
    Error("{} unknow topic:{}", __FUNCTION__, msg->topic);
  }
}

void MqttClient::OnPublish(struct mosquitto* mosq, void* obj, int mid) {
  // 空指针检查
  if (!obj) {
    Error("OnPublish: obj is NULL, mid:{}", mid);
    return;
  }
  
  MqttClient* mqtt = (MqttClient*)obj;
  
  if (!mqtt->m_option) {
    Error("OnPublish: m_option is NULL, mid:{}", mid);
    return;
  }
  
  // 检查是否为历史数据的 ACK
  int expected_mid = mqtt->m_historyMsgMid.load();
  
  if (expected_mid > 0 && mid == expected_mid) {
    // Received PUBACK for history data
    mqtt->m_lastAckMid.store(mid);
    Debug("==>OnPublish ACK received for history data, mid:{}, client_id:{}", 
          mid, mqtt->m_option->sId);
    
    // 通知等待线程 ACK 已收到
    mqtt->m_cvHistoryAck.notify_all();
  }
}

// 日志回调：用于接收 mosquitto 库内部的日志
void MqttClient::OnLog(struct mosquitto* mosq, void* obj, int level, const char* str) {
  MqttClient* mqtt = (MqttClient*)obj;
  
  // 只输出包含 XBROTHER_DEBUG 的日志，避免日志过多
  if (strstr(str, "XBROTHER_DEBUG") != NULL) {
    Info("[MOSQUITTO_LOG] level:{}, client_id:{}, msg:{}", 
         level, mqtt ? mqtt->GetOption()->sId : "NULL", str);
  }
}

// 辅助函数：获取线程 ID 字符串
std::string MqttClient::GetThreadIdStr() {
  std::ostringstream oss;
  oss << std::this_thread::get_id();
  std::string id_str = oss.str();
  // 只取最后6位，方便阅读
  if (id_str.length() > 6) {
    id_str = id_str.substr(id_str.length() - 6);
  }
  return id_str;
}

void MqttClient::PushResource(const std::string& resource) {
  std::lock_guard<std::mutex> lock(m_muResource);
  m_queueResource.emplace(resource);
  m_resourceSize += resource.size();
}

void MqttClient::PushValue(const std::string& spotvalue) {
  std::lock_guard<std::mutex> lock(m_muSpotValue);
  m_queueSpotValue.emplace(spotvalue);
  m_spotValueSize += spotvalue.size();
  if(true == IsConnect()) return;
  Info("BrkTrace enqueue connected:{} queueSize:{} totalBytes:{} dataLen:{} {}",
      IsConnect(), m_queueSpotValue.size(), m_spotValueSize, spotvalue.size(),
       BrkSpotSummary(spotvalue.c_str(), spotvalue.size()));
}

void MqttClient::PushEvent(const std::string& event) {
  std::lock_guard<std::mutex> lock(m_muEvent);
  m_queueEvent.emplace(event);
  m_eventSize += event.size();
}

bool MqttClient::Preprocess(std::shared_ptr<SpotValue>& header, std::shared_ptr<std::vector<SpotValue>>& body) {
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

void MqttClient::ProccessResource() {
  // 防止在推送设备时被插入设备导致缓存结构变化
  std::lock_guard<std::mutex> guard(m_muResource);
  while (!m_queueResource.empty() && IsNeedPushDev()) {
    bool isEOF = false;
    int devNum = 0;
    std::string sPayload = "";
    {
      while (!m_queueResource.empty() && IsNeedPushDev()) {
        string msg = m_queueResource.front();
        m_queueResource.pop();
        int len = msg.size();
        m_resourceSize -= len;
        auto index = msg.find("@EOF");
        if (index != string::npos) {
          Info("catch ResourceEOF, client id:{}", m_option->sId);
          //如果遇到表示结束的Resource节点，则完成前面节点发送后向上发送结束标志
          int totalLen = atoi(msg.substr(4).c_str());
          isEOF = true;
          if (m_allResourceSize != totalLen) {
            Error(
                "client id:{}, IP:{} Send resource len:{} Recv resource "
                "len:{}, devices {}",
                m_option->sId, m_option->sIp, totalLen, m_allResourceSize,
                devNum);
          }
          break;
        }
        m_allResourceSize += len;
        sPayload += msg;
        ++devNum;
        if (sPayload.size() >= (5 * 1024 * 1024)) {
          Error("devices mem is to big: {} M",
                (sPayload.size()) / (1024 * 1024));
          break;
        }
      }
    }
    bool hasPushed = true;
    if (sPayload != "") {
      bool ret = false;
      int retry = 3;
      do {
        ret = PushToServer(sPayload, m_topicPubResource, 0, 0);
        if (!ret) {
          Error("client id:{} ,PushToServer Failed, devices {}", m_option->sId,
                devNum);
        } else {
          Info("push devices {} success", devNum);
        }
        --retry;
      } while (!ret && retry > 0);
      sPayload.clear();
      if (!ret) {
        //推送失败，需要重新推
        SetNotifyWebDev(false);
        SetNeedPushDev(false);
        hasPushed = false;
      }
    }

    //发送Resource结束标志
    if (isEOF) {
      string sEOFTopic = m_topicPubResource + "/EOF";
      bool ret = false;
      int retry = 3;
      do {
        ret = PushToServer("", sEOFTopic, 0, 0);
        if (ret) {
          Info("==>push resource end, client id:{}, topic:{}, devices {}",
               m_option->sId, sEOFTopic, devNum);
          if (hasPushed) {
            SetPushedDev(true);
          }
        } else {
          Error(
              "==>fail to push resource end, client id:{}, topic:{}, devices "
              "{}",
              m_option->sId, sEOFTopic, devNum);
        }
        --retry;
      } while (!ret && retry > 0);
    }
  }
}

void MqttClient::ProccessSpotValue() {
  if (m_queueSpotValue.empty()) {
    return;
  }

  //处理策略：根据缓存数据的大小进行处理，只要有数据就进行处理
  while (m_queueSpotValue.size() > 0 && m_run) {
    auto curTime = std::chrono::steady_clock::now();
    auto dataDuration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastSpotValueProcTime);
    if (m_spotValueSize * 2 < MQTT_MAX_VALUE_LIST_SIZE) {
      int iCount = 0;
      if (!IsConnect() && m_option->needBreakCache) {
        iCount = 60;  //未达到大小,1分钟存一次文件
      } else {
        iCount = 0;
      }
      if (dataDuration.count() < iCount) {
        // Info("BrkTrace processWait: id:{} elapsed:{}s gate:{}s queueSize:{} totalBytes:{}",
        //      m_option->sId, dataDuration.count(), iCount, m_queueSpotValue.size(), m_spotValueSize);
        break;
      }
    }

    m_lastSpotValueProcTime = curTime;
    string sPayload = "";
    int i_sendcount = 0;
    {
      std::lock_guard<std::mutex> guard(m_muSpotValue);
      while (!m_queueSpotValue.empty() && i_sendcount < 100 && m_run) {
        sPayload += m_queueSpotValue.front();
        m_spotValueSize -= m_queueSpotValue.front().size();
        m_queueSpotValue.pop();
        ++i_sendcount;
      }
    }
    // Info("BrkTrace dequeue: id:{} connected:{} count:{} payloadLen:{} queueRemain:{} {}",
    //      m_option->sId, IsConnect(), i_sendcount, sPayload.size(), m_queueSpotValue.size(),
    //      BrkSpotSummary(sPayload.c_str(), sPayload.size()));

    bool bRet = PushToServer(sPayload, m_topicPubSpotValue, 0, 0);
    if (!bRet) {
      //发送失败，判断为离线
      Info("BrkTrace sendFail->cache: id:{} needBreakCache:{} payloadLen:{} {}",
           m_option->sId, m_option->needBreakCache, sPayload.size(),
           BrkSpotSummary(sPayload.c_str(), sPayload.size()));
      if (m_option->needBreakCache) {
        WriteBreakCache(sPayload.c_str(), sPayload.size());
      }
    }
  }
}

void MqttClient::ProccessEvent() {
  if (m_queueEvent.empty()) {
    return;
  }

  //处理策略：根据缓存数据的大小进行处理，只要有数据就进行处理
  while (m_queueEvent.size() > 0 && m_run) {
    auto curTime = std::chrono::steady_clock::now();
    auto dataDuration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_lastEventProcTime);
    if (m_eventSize * 2 < MQTT_MAX_VALUE_LIST_SIZE) {
      int iCount = 0;
      if (!IsConnect() && m_option->needBreakCache) {
        iCount = 60;  //未达到大小,1分钟存一次文件
      } else {
        iCount = 2;
      }
      if (dataDuration.count() < iCount) {
        break;
      }
    }

    m_lastEventProcTime = curTime;
    string sPayload = "";
    {
      std::lock_guard<std::mutex> guard(m_muEvent);
      int i_sendcount = 0;
      while (!m_queueEvent.empty() && i_sendcount < 100 && m_run) {
        sPayload += m_queueEvent.front();
        m_eventSize -= m_queueEvent.front().size();
        m_queueEvent.pop();
        ++i_sendcount;
      }
    }

    bool bRet = PushToServer(sPayload, m_topicPubEvent, 0, 0);
    if (!bRet) {
      //发送失败，判断为离线
      if (m_option->needBreakCache) {
        // WriteBreakCache(sPayload.c_str(), sPayload.size());
      }
    }
  }
}

void MqttClient::PreccessRespTopic() {
  while (!m_queueRespTopic.empty() && m_run) {
    std::lock_guard<std::mutex> guard(m_muRespTopic);
    string resTopic = m_queueRespTopic.front();
    m_queueRespTopic.pop();
    PushToServer("", resTopic, 0, 0);
  }
}

void MqttClient::ClearResource() {
  std::lock_guard<std::mutex> guard(m_muResource);
  Info("begin clearing resource in loacal and north");
  // 清理北向设备前，把本地缓存清理，确保本地与北向一致
  while (!m_queueResource.empty()) {
    m_queueResource.pop();
  }
  m_allResourceSize = 0;
  std::string sClearTopic = m_topicPubResource + "/Xdr-Resource-Full-Dose";
  Info("client id:{}, ClearResource push topic:{}", m_option->sId, sClearTopic.c_str());
  PushToServer("", sClearTopic, 0, 0);
}

void MqttClient::PushRespTopic(const std::string& respTopic) {
  Info("{} client id:{}, topic:{}", __FUNCTION__, m_option->sId, respTopic.c_str());
  std::lock_guard<std::mutex> guard(m_muRespTopic);
  m_queueRespTopic.push(respTopic);
}

void MqttClient::AdjustCacheSize() {
  //内存队列过长，清除队列
  //测点值缓存
  if (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE && m_queueSpotValue.size() > 100) {
    std::lock_guard<std::mutex> guard(m_muSpotValue);
    auto qBefore = m_queueSpotValue.size();
    auto bBefore = m_spotValueSize;
    Error("BrkTrace DROP overflow: id:{} queueSize:{} totalBytes:{} limit:{}",
          m_option->sId, qBefore, bBefore, MQTT_MAX_VALUE_LIST_SIZE);
    while (m_spotValueSize > MQTT_MAX_VALUE_LIST_SIZE * 0.8) {
      m_spotValueSize -= m_queueSpotValue.front().size();
      if (!m_queueSpotValue.empty()) {
        m_queueSpotValue.pop();
      }
    }
    Info("BrkTrace DROP done: id:{} dropped:{} queueRemain:{} bytesRemain:{}",
         m_option->sId, qBefore - m_queueSpotValue.size(), m_queueSpotValue.size(), m_spotValueSize);
  }

  //测点信息缓存
  if (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE && m_queueResource.size() > 100) {
    std::lock_guard<std::mutex> guard(m_muResource);
    Error("AdjustCacheSize resource  queue is full!, client id:{}, size:{}", m_option->sId, m_resourceSize);
    while (m_resourceSize > MQTT_MAX_RESOURCE_LIST_SIZE * 0.8) {
      m_resourceSize -= m_queueResource.front().size();
      if (!m_queueResource.empty()) {
        m_queueResource.pop();
      }
    }
  }

  //事件信息缓存
  if (m_eventSize > MQTT_MAX_VALUE_LIST_SIZE && m_queueEvent.size() > 100) {
    std::lock_guard<std::mutex> guard(m_muEvent);
    Error("AdjustCacheSize spotvalue queue is full!, client id:{}, size:{}", m_option->sId, m_eventSize);
    while (m_eventSize > MQTT_MAX_VALUE_LIST_SIZE * 0.8) {
      m_eventSize -= m_queueEvent.front().size();
      if (!m_queueEvent.empty()) {
        m_queueEvent.pop();
      }
    }
  }

  //清除过期的持久化数据
  auto curTime = std::chrono::steady_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::seconds>(curTime - m_timeLastClean);
  if (duration.count() > 300) {  // 300s
    CleanBreakCache();
    m_timeLastClean = std::chrono::steady_clock::now();
  }
}

void MqttClient::WriteBreakCache(const char* data, int len) {
  Info("BrkTrace writeCache enter: id:{} dataLen:{} dir:{}", m_option->sId, len, m_breakCacheDir);
  if (!NorthUtil::CheckTF() && !localBreakCache) {
    Info("BrkTrace writeCache skip: id:{} no TF card", m_option->sId);
    return;
  }
  if (localBreakCache) {
    std::string cmd = " df  |grep home |awk  '{print $4}'";
    if (!NorthUtil::CheckTF()) {
      cmd = " df |grep /opt/data |awk  '{print $4}'";
    }
    std::string unusage = "";
    writeSystemCmdWithResultNoEndl(cmd, unusage);
    try {
      int unusedSpace = std::stoi(unusage);
      if (unusedSpace < (10485760 / 4)) {
        Error("BrkTrace writeCache diskFull: id:{} unusedKB:{} removing all", m_option->sId, unusedSpace);
        std::string cmd = "rm -rf " + m_breakCacheDir + "/*";
        ExecCmdWithoutResult(cmd);

        return;
      }

    } catch (const std::exception& e) {
      Error("BrkTrace writeCache diskCheck err: id:{} err:{}", m_option->sId, e.what());
      return;
    }
  }

  if (!CanAccess(m_breakCacheDir)) {
    Info("BrkTrace writeCache mkdir: id:{} dir:{}", m_option->sId, m_breakCacheDir);
    mkdir(m_breakCacheDir);
  }

  uint32_t date_code = static_cast<int32_t>(NorthUtil::GetSystemTimeCount() / 3600);
  std::string filename = m_breakCacheDir + "/value_" + to_string(date_code);
  OSFile file;
  int dataLen = len + sizeof(uint32_t);
  char* tempBuff = new char[dataLen + 1];
  memset(tempBuff, 0, dataLen + 1);
  memcpy(tempBuff, &len, sizeof(uint32_t));
  memcpy(tempBuff + sizeof(uint32_t), data, len);
  bool isNew = !CanAccess(filename);
  if (isNew) {
    file.OpenNew(filename.c_str());
  } else {
    file.OpenAdd(filename.c_str());
  }
  file.Write(tempBuff, dataLen);
  file.Sync();
  file.Close();
  delete []tempBuff;
  Info("BrkTrace writeCache done: id:{} file:{} newFile:{} writeLen:{} {}", m_option->sId, filename, isNew, dataLen,
       BrkSpotSummary(data, len));
}

void MqttClient::ReadBreakCache() {
  if (m_option->needBreakCache == 1) {
    if (!CanAccess(m_breakCacheDir)) {
      Error("ReadBreakCache client client id:{}, can not access dir:{}", m_option->sId, m_breakCacheDir);
      return;
    }
  } else {
    // Info("ReadBreakCache client client id:{}, needBreakCache is 0",
    // m_option->sId);
    return;
  }
  Info("BrkTrace readCache begin: id:{} dir:{}", m_option->sId, m_breakCacheDir);

  std::lock_guard<mutex> mu(m_muReadCache);

  char* tempBuff = nullptr;
  vector<string> sub_dirs;
  ScanDir(m_breakCacheDir.c_str(), sub_dirs);
  std::sort(sub_dirs.begin(), sub_dirs.end());
  Info("BrkTrace readCache scan: id:{} fileCount:{}", m_option->sId, sub_dirs.size());
  for (string& value_dir : sub_dirs) {
    if (m_run == false || IsConnect() == false || IsReg() == false) {
      Info("BrkTrace readCache abort: id:{} run:{} connect:{} reg:{}", m_option->sId, m_run, IsConnect(), IsReg());
      break;
    }
    if (value_dir.find("value_") == string::npos) {
      Error("ReadBreakCache value_dir:{} error, client id:{}", value_dir, m_option->sId);
      continue;
    }

    MemMapFile file;
    if (!file.Open(value_dir.c_str(), false)) {
      Error("ReadBreakCache file open error, value_dir:{}, client id:{}", value_dir, m_option->sId);
      continue;
    }
    int file_size = file.FileSize();
    if (file_size <= sizeof(uint32_t)) {
      Error("ReadBreakCache file file_size error, file_size:{}, client id:{}", file_size, m_option->sId);
      continue;
    }
    uint8_t* pFileBase = file.GetBaseAddr();
    if (pFileBase == nullptr) {
      Error("ReadBreakCache file GetBaseAddr error,value_dir:{}, client id:{}", value_dir, m_option->sId);
      continue;
    }
    int file_offset = 0;
    //如果该文件曾经读到一半退出，找到读取位置继续
    auto offsetIter = m_fileOffset.find(value_dir);
    if (offsetIter != m_fileOffset.end()) {
      file_offset = offsetIter->second;
      Info("BrkTrace readCache resume: id:{} file:{} resumeOffset:{}", m_option->sId, value_dir, file_offset);
    }
    Info("BrkTrace readCache openFile: id:{} file:{} fileSize:{} startOffset:{}",
         m_option->sId, value_dir, file_size, file_offset);
    int buffLen = 0;
    int ErrorCount = 0;
    int failDelay = 100;
    int maxDelay = 60000;  // 60s
    int succDelay = 1000;  // 1s
    int predataSize = -1;
    int ratio = 0;
    int recordIdx = 0;
    while (true) {
      if (m_run == false || IsConnect() == false || IsReg() == false) {
        Info("BrkTrace retrans interrupted: id:{} file:{} offset:{} records:{} run:{} connect:{} reg:{}",
             m_option->sId, value_dir, file_offset, recordIdx, m_run, IsConnect(), IsReg());
        if (tempBuff) delete[] tempBuff;
        file.Close();
        //异常导致读取文件到一半退出，记录读取位置
        m_fileOffset[value_dir] = file_offset;
        Info("BrkTrace retrans saveOffset: id:{} file:{} offset:{}", m_option->sId, value_dir, file_offset);
        return;
      }
      if (file_offset >= file_size) {
        Info("BrkTrace retrans fileEnd: id:{} file:{} offset:{} fileSize:{} records:{}",
             m_option->sId, value_dir, file_offset, file_size, recordIdx);
        break;
      }
      int dataSize;
      // Info("{} size int：{} datesize: {}, file_offset: {}, client id:{}",
      // __FUNCTION__, sizeof(uint32_t), dataSize, file_offset, m_option->sId);
      memcpy((void*)&dataSize, pFileBase + file_offset, sizeof(uint32_t));
      Info(" {} file: {} datesize: {},offset: {}, client id:{}", __FUNCTION__, value_dir, dataSize, file_offset, m_option->sId);
      file_offset += sizeof(uint32_t);
      if (dataSize <= 0 || dataSize > 1048576) {
        Error(
            "ReadBreakCache value_dir:{} read error, dataSize:{},file_size:{}, "
            "client id:{}",
            value_dir, dataSize, file_size, m_option->sId);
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
          Error("SearchRecData buf_decompress new fail, client id:{}", m_option->sId);
          break;
        }
      }

      {
        try {
          if (predataSize > 0) {
            ratio = dataSize / predataSize;
          }
          predataSize = dataSize;
          if (ratio > 10) {
            //std::this_thread::sleep_for(std::chrono::milliseconds(100));
          }
        } catch (const std::exception& e) {
          Error("error : {}", e.what());
        }
      }

      memcpy(tempBuff, pFileBase + file_offset, dataSize);
      
      // ========== 发送历史数据并等待 ACK ==========
      recordIdx++;
      PrintPubCount(m_topicPubHistory);
      
      int qos = (m_feature == "v2.0.0-qos1") ? 1 : 0;
      
      Info("BrkTrace retrans send:file:{} rec:{} offset:{} dataSize:{} qos:{}  {}",
          value_dir, recordIdx, file_offset, dataSize, qos,
           BrkSpotSummary(tempBuff, dataSize));
      
      int mid = 0;
      int rc = mosquitto_publish(m_mosq, &mid, m_topicPubHistory.c_str(), dataSize, 
                                  tempBuff, qos, false);
      
      if (rc == MOSQ_ERR_SUCCESS) {
        Info("BrkTrace retrans pubOk: id:{} mid:{} qos:{} rec:{} dataSize:{}",
             m_option->sId, mid, qos, recordIdx, dataSize);
        
        // 只有 QoS 1 才需要等待 ACK
        if (qos == 1) {
          // 记录 mid 并等待 ACK
          m_historyMsgMid.store(mid);
          m_lastAckMid.store(0);  // 重置 ACK 标记
        
          // 等待 ACK，支持超时重试
          const int ackTimeout = 30000;  // ACK 超时时间 30 秒
          const int maxRetries = 3;      // 最大重试次数
          int retryCount = 0;
          bool ackReceived = false;
        
          while (retryCount <= maxRetries && m_run && IsConnect() && IsReg()) {
            // 等待 ACK，使用条件变量
            std::unique_lock<std::mutex> lock(m_muHistoryAck);
            auto waitResult = m_cvHistoryAck.wait_for(lock, std::chrono::milliseconds(ackTimeout), [this, mid]() {
              return m_lastAckMid.load() == mid || !m_run || !IsConnect() || !IsReg();
            });
          
            // 检查是否收到 ACK
            if (m_lastAckMid.load() == mid) {
              ackReceived = true;
              Debug("ReadBreakCache [ThreadID: {}] ACK confirmed, mid:{}, retries:{}, client id:{}",
                    GetThreadIdStr(), mid, retryCount, m_option->sId);
              break;
            }
          
            // 检查是否需要退出
            if (!m_run || !IsConnect() || !IsReg()) {
              Warn("ReadBreakCache [ThreadID: {}] exiting wait loop, m_run:{}, IsConnect:{}, IsReg:{}, saving offset, client id:{}",
                   GetThreadIdStr(), m_run, IsConnect(), IsReg(), m_option->sId);
              m_fileOffset[value_dir] = file_offset;
              if (tempBuff) {
                delete[] tempBuff;
                tempBuff = nullptr;
              }
              return;
            }
          
            // ACK 超时，重试
            retryCount++;
            if (retryCount <= maxRetries) {
              Warn("ReadBreakCache [ThreadID: {}] ACK timeout, mid:{}, retry:{}/{}, resending, client id:{}",
                   GetThreadIdStr(), mid, retryCount, maxRetries, m_option->sId);
            
              // 重新发送（使用相同的 QoS）
              rc = mosquitto_publish(m_mosq, &mid, m_topicPubHistory.c_str(), dataSize, 
                                      tempBuff, qos, false);
              if (rc == MOSQ_ERR_SUCCESS) {
                m_historyMsgMid.store(mid);
                m_lastAckMid.store(0);
                Debug("ReadBreakCache [ThreadID: {}] resent history data, new mid:{}, client id:{}",
                      GetThreadIdStr(), mid, m_option->sId);
              } else {
                Error("ReadBreakCache [ThreadID: {}] resend failed: {}, client id:{}",
                      GetThreadIdStr(), mosquitto_strerror(rc), m_option->sId);
                break;  // 重发失败，退出重试循环
              }
            }
          }
        
          if (ackReceived) {
            file_offset += dataSize;
            failDelay = 100;
            succDelay = std::max(succDelay - 100, 100);
            Info("BrkTrace retrans ackOk: id:{} mid:{} rec:{} newOffset:{}", m_option->sId, mid, recordIdx, file_offset);
            std::this_thread::sleep_for(std::chrono::milliseconds(succDelay));
          } else {
            file_offset -= sizeof(uint32_t);
            m_fileOffset[value_dir] = file_offset;
            failDelay = std::min(failDelay * 2, maxDelay);
            Error("BrkTrace retrans ackFail: id:{} mid:{} retries:{} rec:{} saveOffset:{}",
                  m_option->sId, mid, retryCount, recordIdx, file_offset);
            std::this_thread::sleep_for(std::chrono::milliseconds(failDelay));
          }
        } else {
          file_offset += dataSize;
          failDelay = 100;
          succDelay = std::max(succDelay - 100, 100);
          Info("BrkTrace retrans qos0ok: id:{} rec:{} newOffset:{}", m_option->sId, recordIdx, file_offset);
          std::this_thread::sleep_for(std::chrono::milliseconds(succDelay));
        }
      } else {
        file_offset -= sizeof(uint32_t);
        failDelay = std::min(failDelay * 2, maxDelay);
        Error("BrkTrace retrans pubFail: id:{} err:{} rec:{} file:{} offset:{}",
              m_option->sId, mosquitto_strerror(rc), recordIdx, value_dir, file_offset);
        std::this_thread::sleep_for(std::chrono::milliseconds(failDelay));
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(failDelay));
    }
    file.Close();
    FileTool::RemoveFile(value_dir.c_str());
    //读完的文件从记录中删掉
    if (m_fileOffset.find(value_dir) != m_fileOffset.end()) {
      m_fileOffset.erase(value_dir);
    }
    Info("BrkTrace retrans fileComplete: id:{} file:{} totalRecords:{}", m_option->sId, value_dir, recordIdx);
  }

  if (tempBuff) {
    delete[] tempBuff;
  }
  Info("BrkTrace readCache end: id:{} filesProcessed:{}", m_option->sId, sub_dirs.size());
}

void MqttClient::CleanBreakCache() {
  if (access(m_breakCacheDir.c_str(), F_OK) == 0) {
    string sCmd = "find " + m_breakCacheDir + " -mmin +" + to_string(int(m_option->dMaxCache * 60 * 24)) +
                  R"( -name "value_*" -exec rm -rf {} \;)";
    int rtn = system(sCmd.c_str());
    Info("BrkTrace cleanCache: id:{} maxDays:{} rtn:{} cmd:{}", m_option->sId, m_option->dMaxCache, rtn, sCmd);
  }
}

bool MqttClient::PushToServer(void* payloadData, const int& payloadLen, const std::string& topic, const uint& Qos,
                              const uint& retained) {
  PrintPubCount(topic);
  if (m_run && IsConnect() && IsReg()) {
    int rc = mosquitto_publish(m_mosq, NULL, topic.c_str(), payloadLen, payloadData, 0, false);
    if (rc == MOSQ_ERR_SUCCESS) {
      return true;
    } else {
      Error("BrkTrace publish fail: id:{} topic:{} len:{} err:{}",
            m_option->sId, topic, payloadLen, mosquitto_strerror(rc));
    }
  } 
  return false;
}

bool MqttClient::PushToServer(const std::string& payloadData, const std::string& topic, const uint& Qos,
                              const uint& retained) {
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

void MqttClient::SetNotifyWebDev(bool notify) {
  m_isNotifyWebDev.store(notify);
}

bool MqttClient::IsNotifyWebDev() { return m_isNotifyWebDev.load(); }

void MqttClient::SetNeedPushDev(bool isNeed) { m_isNeedPushDev.store(isNeed); }

bool MqttClient::IsPushedDev() { return m_PushDev.load(); }

void MqttClient::SetPushedDev(bool isPushed) { m_PushDev.store(isPushed); }

bool MqttClient::IsNeedPushDev() { return m_isNeedPushDev.load(); }

int MqttClient::GetAllResourceSize() {
  std::lock_guard<std::mutex> lock(m_muResource);
  return m_allResourceSize;
}

void MqttClient::SetVersion(const std::string& ver) {
  std::lock_guard<std::mutex> lock(m_muOther);

  m_version = ver;
}
bool MqttClient::IsNewVersionKE() {
  // XTWIN:new  V3R4:old
  return m_version == "XTWIN";
}
void MqttClient::SetConnect(bool flag) {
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