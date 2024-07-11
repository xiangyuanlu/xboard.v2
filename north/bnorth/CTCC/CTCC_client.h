/*
报文类型
LOGIN 101
SUREADY 103
ASK_SCHEMECONFIG 201
ASK_FACTORYCONFIG 301
SEND_FACTORYCONFIG 303
SEND_ALARM 601
*/
#pragma once
#include <condition_variable>

#include "CTCC_message.h"
#include "alarm/failed_alarm_recorder.h"
#include "src/b_client.h"

namespace xbrother {
namespace xboard {

//注册配置
struct RegisterConf {
  std::string name;      //注册认证用户名
  std::string password;  //注册认证密码
  std::string IP;        //注册机IP,用于标识
  std::string URL;       //注册机URL
};

//用于主动上报SC业务
struct CTCCSCConf {
  std::string IP;       //采集机IP
  std::string port;     //采集机端口
  std::string address;  //采集机url路径
  std::string URL;      //采集机URL
};

class CTCCContext;

class CTCCClient : public BClient, public FailedAlarmRecorder {
 public:
  CTCCClient(const ClientConf& clientConf, const std::string& fileDir)
      : BClient(clientConf, fileDir), m_context(nullptr), m_runFlag(false) {}

  CTCCClient(const ClientConf& clientConf, const std::string& fileDir, std::size_t failedPos)
      : BClient(clientConf, fileDir), FailedAlarmRecorder(failedPos), m_context(nullptr), m_runFlag(false) {}

  static std::string GetStatusDescription(BClientState clientState);

  void InitMessageProxy() override;

  bool SCUpdateOption(const nlohmann::json& sourceJson) override;

  bool UpdateOption(const nlohmann::json& sourceJson) override;

  bool GetOption(nlohmann::json& result, bool includeTemplate = true) override;

  void Init(CTCCContext* context);

  void Start() override;

  void Stop() override;

  void Release() override;

  ResponseType SendToSCRegister(const SoapMessage& req, SoapResponse& resp) override;

  ResponseType SendToSCWorker(const SoapMessage& req, SoapResponse& resp) override;

 public:
  void SetReconnectCallback(std::function<void()> func) { m_reconnectCallback = func; }

  bool UploadCurrAlarms(std::vector<std::shared_ptr<TAlarmInfo>>& alarmInfos, std::set<std::string>& alarmDirty);

  bool ReUploadAlarm(std::vector<std::shared_ptr<TAlarmInfo>> alarmInfos);

  void SendSmartDoor(const SendSmartDoorInfo& reqInfo);

  void SendDoorEvent(const SendDoorEventInfo& reqInfo);

  void SendSmartDoorUser(const SendSmartDoorUserInfo& reqInfo);

  void SendDevicesData(const SendDevicesDataInfo& reqInfo);

  void SendDevicesData(std::unordered_map<std::string, std::set<std::string>>& vecDivices);

  bool CommandLog(const std::string& reqArgs, std::string& result);

  bool AskSchemeconfig();

  bool AskFactotyConfig();

  bool SendFactotyConfig();

 private:
  void Run();

  bool Login();

  bool CheckLogin();

  bool CheckSCWorkerAvailable();

  void Heartbeat();

 private:
  SoapMessage CreateRequestMsg(const std::string& pkType, const nlohmann::json& args);

 private:
  CTCCContext* m_context;
  RegisterConf m_registerConf;       // SC注册机配置
  CTCCSCConf m_SCConf;               // SC采集机配置
  std::thread m_processThread;       //主线程，注册和持久化业务
  std::atomic<bool> m_runFlag;       //运行状态。如果为false，停止所有活动
  std::mutex m_runMtx;               //运行状态互斥量
  std::condition_variable m_runVar;  //运行状态条件变量

  std::function<void()> m_reconnectCallback;
};

}  // namespace xboard
}  // namespace xbrother
