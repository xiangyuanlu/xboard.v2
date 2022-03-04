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

inline int64_t getCurTime_ms() {
  timeval tv;
  gettimeofday(&tv, 0);
  return (int64_t)tv.tv_sec * 1000 + (int64_t)tv.tv_usec / 1000;
}

MqttClient::MqttClient() {
  m_isRegister = false;
  m_pubCount = 0;
  m_isConnect = false;
  m_regtime = 0;
}
MqttClient::~MqttClient() {
  if (m_mosq != nullptr) {
    mosquitto_lib_cleanup();
  }
}

int MqttClient::Init(const std::string& guid, const std::string& ip, int port, const std::string& name) {
  std::cout << "MqttClient::Init" << std::endl;
  m_ip = ip;
  m_port = port;
  m_guid = guid;

  //创建
  m_mosq = mosquitto_new(guid.c_str(), true, this);
  if (m_mosq == NULL) {
    Error("[%s] mosquitto_new failed, guid:%s, ip:%s", __FUNCTION__, guid, ip);
    return 1;
  }

  //注册信息
  RootAttributes ra;
  ra.set_device_id(guid.c_str());
  ra.set_name(name.c_str());
  ra.set_addr("192.168.33.173");  //这个需要平台参数送过来 本地IP，用于页面展示

  m_usrName = "register";
  m_passWord = ra.SerializeAsString();

  //设置账号密码
  if (mosquitto_username_pw_set(m_mosq, m_usrName.c_str(), m_passWord.c_str()) != MOSQ_ERR_SUCCESS) {
    Error("[%s] mosquitto_username_pw_set failed, guid:%s, ip:%s", __FUNCTION__, guid, ip);
    mosquitto_destroy(m_mosq);
    return 1;
  }

  //设置回调
  mosquitto_disconnect_callback_set(m_mosq, &MqttClient::DisConnect);
  mosquitto_connect_callback_set(m_mosq, &MqttClient::OnConnect);
  mosquitto_publish_callback_set(m_mosq, &MqttClient::OnPublish);
  mosquitto_subscribe_callback_set(m_mosq, &MqttClient::OnSubscribe);
  mosquitto_message_callback_set(m_mosq, &MqttClient::OnMessage);

  //连接
  int rc = mosquitto_connect_async(m_mosq, m_ip.c_str(), m_port, 15);
  if (rc != MOSQ_ERR_SUCCESS) {
    mosquitto_destroy(m_mosq);
    std::cout << "mosquitto_connect error" << std::endl;
    Error("[%s] mosquitto_connect_async error, erroinfo:%s", __FUNCTION__, mosquitto_strerror(rc));
    return 1;
  }

  //启动
  rc = mosquitto_loop_start(m_mosq);
  if (rc != MOSQ_ERR_SUCCESS) {
    mosquitto_destroy(m_mosq);
    std::cout << "mosquitto_loop_start failed, erromsg:" << mosquitto_strerror(rc) << std::endl;
    Error("[%s] mosquitto_loop_start error, erroinfo:%s", __FUNCTION__, mosquitto_strerror(rc));
    return 1;
  }

  //填充topic
  InitTopic(m_guid);

  return 0;
}

void MqttClient::InitTopic(const std::string& SN) {
  /*业务场景
  上行：数据采集--->mqtt--->第三方
  下行：第三方--->mqtt--->数据采集
  */
  //上行注册
  m_mapTopics[TOPIC_PUSH_REG] = "mrpc/response/" + SN + "/xbt.v2.SouthCtrl/Register";
  //上行推送测点值
  m_mapTopics[TOPIC_PUSH_VALUE] = "xlink/v1/" + SN + "/bizmod.UpSide/PushValue";
  //上行推送测点信息
  m_mapTopics[TOPIC_PUSH_RESOURCE] = "xlink/v1/" + SN + "/bizmod.UpSide/PushResource";
  //下行设置测点值 请求
  m_mapTopics[TOPIC_SUB_SETMETRIC_REQ] = "mrpc/request/" + SN + "/bizmod.DownSide/SetValue/";
  //下行设置测点值 回调
  m_mapTopics[TOPIC_PUSH_SETMETRIC_RESQ] = "mrpc/response/" + SN + "/bizmod.DownSide/SetValue/";
  //下行获取测点信息 请求
  m_mapTopics[TOPIC_SUB_GETRESOURCE_REQ] = "mrpc/request/" + SN + "/bizmod.DownSide/GetResource/";
  //下行获取测点信息 回调
  m_mapTopics[TOPIC_PUSH_GETRESOURCE_RESQ] = "mrpc/response/" + SN + "/bizmod.DownSide/GetResource/";
}

void MqttClient::TryDoReg() {
  if ((getCurTime_ms() - m_regtime) > 10000)  // 10s未注册则注册一次
  {
    m_regtime = getCurTime_ms();
    std::cout << "TryDoReg:" << m_regtime << std::endl;
    DoSubscribe();
  }
}

void MqttClient::OnConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  printf("==========================OnConnect: %s time:%ld \n", mosquitto_connack_string(reason_code), getCurTime_ms());
  Debug("[%s] msg:%s", __FUNCTION__, mosquitto_connack_string(reason_code));
  if (reason_code == 0) {
    MqttClient* mqtt = (MqttClient*)obj;
    mqtt->SetConnect(true);
    if (mqtt->IsReg() == false) {
      mqtt->DoSubscribe();
    }
  }
}

void MqttClient::DisConnect(struct mosquitto* mosq, void* obj, int reason_code) {
  printf("==========================DisConnect: %s time:%ld \n", mosquitto_connack_string(reason_code), getCurTime_ms());
  Warn("[%s] msg:%s", __FUNCTION__, mosquitto_connack_string(reason_code));
  MqttClient* mqtt = (MqttClient*)obj;
  mqtt->SetConnect(false);
}

void MqttClient::DoSubscribe() {
  std::cout << "===================DoSubscribe" << std::endl;
  //订阅注册
  int rc = mosquitto_subscribe(m_mosq, NULL, m_mapTopics[TOPIC_PUSH_REG].c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_strerror:" << mosquitto_strerror(rc) << std::endl;
    Error("[%s] mosquitto_subscribe error, info:%s", mosquitto_strerror(rc));
  }
  //订阅下行设置数据
  rc = mosquitto_subscribe(m_mosq, NULL, (m_mapTopics[TOPIC_SUB_SETMETRIC_REQ] + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_strerror:" << mosquitto_strerror(rc) << std::endl;
    Error("[%s] mosquitto_subscribe error, info:%s", mosquitto_strerror(rc));
  }
  //订阅下行拉取测点信息
  rc = mosquitto_subscribe(m_mosq, NULL, (m_mapTopics[TOPIC_SUB_GETRESOURCE_REQ] + "#").c_str(), 1);
  if (rc != MOSQ_ERR_SUCCESS) {
    std::cout << "mosquitto_strerror:" << mosquitto_strerror(rc) << std::endl;
    Error("[%s] mosquitto_subscribe error, info:%s", mosquitto_strerror(rc));
  }
}

void MqttClient::OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos) {
  printf("[%s] \n", __FUNCTION__);
  bool have_subscription = false;

  for (int i = 0; i < qos_count; i++) {
    if (granted_qos[i] <= 2) {
      have_subscription = true;
    }
  }
  if (have_subscription == false) {
    Error("[%s], Error: All subscriptions rejected", __FUNCTION__);
  }
}

void MqttClient::OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg) {
  printf("[%s], topic:%s qos:%d \n", __FUNCTION__, msg->topic, msg->qos);
  Info("[%s], topic:%s, qos:%d", __FUNCTION__,msg->topic, msg->qos);
  MqttClient* mqtt = (MqttClient*)obj;
  //注册回调
  if (strncmp(msg->topic, mqtt->GetTopic(TOPIC_PUSH_REG).c_str(), mqtt->GetTopic(TOPIC_PUSH_REG).size()) == 0) {
    RegisterResponse reg;
    reg.ParseFromArray(msg->payload, msg->payloadlen);
    std::string token = reg.token();
    Info("[%s], token:%s", token);
    //设置token
    mqtt->SetReg(token);
    //断开连接 备注：看下是否有阻塞
    mosquitto_disconnect(mqtt->GetMos());
    //重设账号密码
    mosquitto_username_pw_set(mqtt->GetMos(), token.c_str(), mqtt->GetPassWord().c_str());
    //重新连接 到这里为止，认为注册成功，等待推送数据
    int rc = mosquitto_connect_async(mqtt->GetMos(), mqtt->GetIp().c_str(), mqtt->GetPort(), 15);
    if (rc != MOSQ_ERR_SUCCESS) {
      std::cout << "mosquitto_connect error" << std::endl;
      Error("[%s], mosquitto_connect_async error, info:%s", __FUNCTION__, mosquitto_strerror(rc));
    }
  }
  //下行设置测点值
  else if (strncmp(msg->topic, mqtt->GetTopic(TOPIC_SUB_SETMETRIC_REQ).c_str(), mqtt->GetTopic(TOPIC_SUB_SETMETRIC_REQ).size()) == 0) {
    Valpkg vp;
    vp.ParseFromArray(msg->payload, msg->payloadlen);
    auto resource_id = vp.resource_id();
    auto value = vp.value();
    auto msgID = std::string(msg->topic + mqtt->GetTopic(TOPIC_SUB_SETMETRIC_REQ).size());

    Info("[%s], resource_id:%s, value:%s", resource_id, value);
    std::cout << "===========resource_id:" << resource_id << " value:" << value << std::endl;
    std::string pubTopic = "";
    //设置值
    int rc = MqttCenter::GetInstance().Control(resource_id, value);
    if (rc == 0) {
      pubTopic = mqtt->GetTopic(TOPIC_PUSH_SETMETRIC_RESQ) + msgID + "/OK";
    } else {
      pubTopic = mqtt->GetTopic(TOPIC_PUSH_SETMETRIC_RESQ) + msgID + "/FAIL";
    }

    //回调
    int rc_mos = mosquitto_publish(mqtt->GetMos(), NULL, pubTopic.c_str(), 0, "", 0, false);
    if (rc_mos != MOSQ_ERR_SUCCESS) {
      Error("[%s], mosquitto_publish error, info:%s", __FUNCTION__, mosquitto_strerror(rc_mos));
    } else {
      std::cout << "mosquitto_publish topic:" << pubTopic << std::endl;
      Info("[%s] mosquitto_publish, topic:%s", __FUNCTION__, pubTopic);
    }
  }
  //下行获取测点信息
  else if (strncmp(msg->topic, mqtt->GetTopic(TOPIC_SUB_GETRESOURCE_REQ).c_str(), mqtt->GetTopic(TOPIC_SUB_GETRESOURCE_REQ).size()) == 0) {
    std::string topGetResource = msg->topic;
    std::string req = "request";
    topGetResource = topGetResource.replace(topGetResource.find("request"), req.size(), "response");
    topGetResource += "/OK";
    //调用获取测点信息接口
    int rc_mos = MqttCenter::GetInstance().GetResource();
    //回调
    std::cout << "topGetResource:" << topGetResource << std::endl;
    rc_mos = mosquitto_publish(mqtt->GetMos(), NULL, topGetResource.c_str(), 0, "", 0, false);
    if (rc_mos != MOSQ_ERR_SUCCESS) {
      Error("[%s], mosquitto_publish error, info:%s", __FUNCTION__, mosquitto_strerror(rc_mos));
    } else {
      Info("[%s] mosquitto_publish, topic:%s", __FUNCTION__, topGetResource);
    }
  }
}

void MqttClient::OnPublish(struct mosquitto* mosq, void* obj, int mid) { std::cout << "OnPublish" << std::endl; }

int MqttClient::PushResource(const std::string& pubData) {
  // std::cout<<"MqttClient::PushResource"<<std::endl;
  std::string topic = m_mapTopics[TOPIC_PUSH_RESOURCE];
  return Push(topic, pubData);
}

int MqttClient::PushValue(const std::string& pubData) {
  std::string topic = m_mapTopics[TOPIC_PUSH_VALUE];
  return Push(topic, pubData);
}

int MqttClient::Push(const std::string& topic, const std::string& pubData) {
  m_pubCount++;
  //是否连接
  if (IsConnect()) {
    //是否注册
    if (IsReg()) {
      if (m_pubCount % 50 == 0) {
        std::cout << "m_pubCount:" << m_pubCount << "  MqttClient::Push topic:" << topic << std::endl;
      }

      int rc = mosquitto_publish(m_mosq, NULL, topic.c_str(), strlen(pubData.c_str()), pubData.c_str(), 2, false);
      if (rc == MOSQ_ERR_SUCCESS) {
        return 0;
      } else {
        //发布失败
        std::cout << "Push error:" << mosquitto_strerror(rc) << std::endl;
        Error("[%s], mosquitto_publish error, info:%s", __FUNCTION__, mosquitto_strerror(rc));
      }
    } else {
      std::cout << "=============un register=============" << std::endl;
      TryDoReg();
      Error("[%s], undo register", __FUNCTION__);
    }
  } else {
    if (m_pubCount % 50 == 0) {
      std::cout << "connect is error" << std::endl;
      Error("[%s], connect is error", __FUNCTION__);
    }
  }
  return 1;
}

}  // namespace xboard
}  // namespace xbrother