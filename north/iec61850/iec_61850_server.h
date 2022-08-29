#pragma once

#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>

#include "OpenXLSX.hpp"
#include "libiec61850/hal_thread.h"
#include "libiec61850/iec61850_model.h"
#include "libiec61850/iec61850_config_file_parser.h"
#include "libiec61850/iso_connection_parameters.h"
#include "libiec61850/iec61850_dynamic_model.h"
#include "libiec61850/iec61850_server.h"
#include "libiec61850/mms_value.h"
#include "north_define.h"
#include "internal/pkg/util/valuetrans.h"
#include "signal.h"
#include "pkg/util/log/log.h"
#include "iec_61850_center.h"

namespace xbrother {
namespace xboard {

class IecServer {
  private:
  //static IecServer* m_instence;
  IecServer();

 public:
  //单例
  static IecServer& GetInstance() {
    static IecServer instance;
    return instance;
  }
  ~IecServer();
  IecServer(const IecServer&) = delete;
  IecServer& operator=(const IecServer&) = delete;
 public:
  //初始化
  bool Init();
  //连接
  bool Connect();
  //断开连接，断开之后 client无法在连，待查看
  bool DisConnect();
  //启动
  void Start();
  //停止
  void Stop();
  //设置配置
  void SetOption(std::shared_ptr<TNorthOption> option);
  //获取配置
  std::shared_ptr<TNorthOption> GetOption();
  //任务线程处理
  void Run();
  //推送测点数据
  void PushValue(const std::list<SpotValue>& s_list);
  //处理数据
  void ProccessSpotValue();
  //获取连接状态
  std::string GetConnectStatus();

  private:
  //信号处理
  void sigint_handler(int signalld);
  //解析映射表格文件
  bool ParseXlsx(const std::string);
  //字符串替换
  std::string MakeString(const std::string);
  //遥控回调函数
  static ControlHandlerResult controlHandlerForBinaryOutput(ControlAction action, void* parameter, MmsValue* value, bool test);
  //遥调回调函数
  static MmsDataAccessError writeAccessHandler(DataAttribute* dataAttribute,MmsValue* value,ClientConnection connection,void* parameter);
  //static ControlHandlerResult YTcontrolHandlerForBinaryOutput(ControlAction action, void* parameter, MmsValue* value, bool test);
  //文件服务连接
  static void connectionHandler(IedServer self, ClientConnection connection, bool connected, void* parameter);
  //文件处理
  static MmsError fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service, const char* localFilename, const char* otherFilename);

 private:
  std::string m_url;
  std::list<SpotValue> spotlist;
  //映射表地址
  std::string xlsx_path;
  std::string cfg_path;
  //文件服务日志地址
  std::string log_path;
  int tcpPort;
  //映射表
  std::vector<std::unordered_map<std::string,std::string>> ref_resource_map;
  std::vector<std::unordered_map<std::string,std::string>> resource_ref_map;
  int m_pubCount;

 private:
  //配置
  std::shared_ptr<TNorthOption> m_option;
  // Ied配置

  // ied服务器
  IedServer iserver;
  //ied模型
  IedModel* imodel=nullptr;
  //mms服务器
  MmsServer mms_server;
  //队列锁
  std::mutex m_mutex;
  //线程对象
  std::thread m_threadRun;
  //线程控制
  bool m_run;
};

}  // namespace xboard

}  // namespace xbrother

//文件服务连接
//static void connectionHandler(IedServer self, ClientConnection connection, bool connected, void* parameter);
//文件处理
//static MmsError fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service, const char* localFilename, const char* otherFilename);