#pragma once

#include <mosquitto.h>

#include <atomic>
#include <chrono>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "internal/pkg/proto/north/north.pb.h"
#include "mqtt_center.h"
#include "north_util.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

//接口定义
const std::string TOPIC_PUSH_REG = "TOPIC_PUSH_REG";
const std::string TOPIC_PUSH_VALUE = "TOPIC_PUSH_VALUE";
const std::string TOPIC_PUSH_RESOURCE = "TOPIC_PUSH_RESOURCE";
const std::string TOPIC_SUB_SETMETRIC_REQ = "TOPIC_SUB_SETMETRIC_REQ";
const std::string TOPIC_PUSH_SETMETRIC_RESQ = "TOPIC_PUSH_SETMETRIC_RESQ";
const std::string TOPIC_SUB_GETRESOURCE_REQ = "TOPIC_SUB_GETRESOURCE_REQ";
const std::string TOPIC_PUSH_GETRESOURCE_RESQ = "TOPIC_PUSH_GETRESOURCE_RESQ";

/*
KE平台业务逻辑
1 连接
2 注册
3 推送测点信息
4 推送测点值
*/

class MqttClient {
  public:
  MqttClient();
  ~MqttClient();
  //初始化
  int Init(const std::string& guid, const std::string& ip, int port, const std::string& name);
  //推送
  int Push(const std::string& topic, const std::string& pubData);
  //获取版本标识 待KE平台实现
  int GetVersion() { return 1; }
  //推送测点值
  int PushValue(const std::string& pubData);
  //推送测点信息
  int PushResource(const std::string& pubData);

  private:
  //订阅
  void DoSubscribe();
  //初始化接口标识
  void InitTopic(const std::string& sn);
  //是否需要再次发起注册
  void TryDoReg();

  public:
  //获取成员变量函数
  mosquitto* GetMos() { return m_mosq; }
  bool IsReg() { return m_isRegister; }
  bool IsConnect() { return m_isConnect; }
  std::string GetTopic(const std::string& name) { return m_mapTopics[name]; }
  std::string GetPassWord() { return m_passWord; }
  void SetReg(const std::string& token) {
    m_token = token;
    m_isRegister = true;
  }
  std::string GetIp() { return m_ip; }
  int GetPort() { return m_port; }
  void SetConnect(bool flag) { m_isConnect = flag; }

  public:
  //断开连接回调
  static void DisConnect(struct mosquitto* mosq, void* obj, int reason_code);
  //连接回调
  static void OnConnect(struct mosquitto* mosq, void* obj, int reason_code);
  //发布回调
  static void OnPublish(struct mosquitto* mosq, void* obj, int mid);
  //订阅回调
  static void OnSubscribe(struct mosquitto* mosq, void* obj, int mid, int qos_count, const int* granted_qos);
  //订阅到数据回调
  static void OnMessage(struct mosquitto* mosq, void* obj, const struct mosquitto_message* msg);

  private:
  std::string m_ip;
  int m_port;
  std::string m_usrName;
  std::string m_passWord;
  std::string m_guid;
  bool m_isRegister;
  bool m_isGetVersion;
  std::string m_token;
  std::map<std::string, std::string> m_mapTopics;
  int m_pubCount;//用于打印
  bool m_isConnect;
  int64_t m_regtime;

  private:
  mosquitto* m_mosq;
};

}  // namespace xboard

}  // namespace xbrother
