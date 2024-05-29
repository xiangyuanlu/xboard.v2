#pragma once

#include <time.h>

#include <atomic>
#include <cinatra.hpp>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

//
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
#include "internal/pkg/config/envconf.h"
#include "signal.h"
#include "pkg/util/log/log.h"
#include "iec_61850_center.h"

#include "iec_resource_manager.h"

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

  //初始化
  int Init();
  //启动
  int Start();
  //停止
  void Stop();
  //设置配置
  void SetOption(std::shared_ptr<TNorthOption> option);
  //获取配置
  std::shared_ptr<TNorthOption> GetOption();
  //任务线程处理
  void Run();
  //监控下层设备线程
  void Moniter();
  //推送测点数据
  void PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);
  //处理数据
  void ProccessSpotValue();
  //获取连接状态
  bool GetServerStatus();
  //设置端口
  void setPort(int port);
  //设置日志文件服务路径
  void setFileServicePath(const std::string fileLogPath);
  //获取cfg模型文件地址
  std::string getCfgFilePath();
  // std::string getCfgFileName();
  //获取datamap文件地址
  std::string getDataMapFilePath();
  // std::string getDataMapFileName();
  std::string getTemCfgPath();
  std::string getTemDataMapPath();
  int getPort();
  //获取日志文件服务路径
  std::string getFileServicePath();
  //设置导入配置标志位
  void setImportFlag(bool flag);
  //获取导入标志位
  bool getImportFlag();
  bool checkDataMapImport(std::string& result);
  bool checkCfgModelImport(std::string& result);
  bool checkCfgModel(const std::string& path);
  void moveTemCfgModel();
  void moveTemDataMap();
  void cleanTemFile();
  static bool checkFileExists(const std::string& path);

  void SetMonitDevices(const std::string& devices);
  std::vector<std::string>& GetMonitDevices();
  // 1开启，0关闭
  void ControlMonitBoards(const std::vector<std::string>& boards, int status);

  //获取被监控设备状态
  bool GetBoardStatus(const std::vector<std::string>& boards, bool expectStatus);

  void notifyToXboard(HTTP_METHOD method, const std::string& uri, const std::string& data);

 private:
  //工具函数

  // //加载路径配置文件
  // bool Loadconfig(const std::string& config_file);
  //遥测更新函数
  bool updateYC(const std::string& ref, const std::string& value);
  //遥信更新函数
  bool updateYX(const std::string& ref, bool val_bool);
  bool updateYX(const std::string& ref, const std::string& val);
  //遥控回调函数
  static ControlHandlerResult controlHandlerForBinaryOutput(ControlAction action, void* parameter, MmsValue* value, bool test);
  //遥调回调函数
  static MmsDataAccessError writeAccessHandler(DataAttribute* dataAttribute,MmsValue* value,ClientConnection connection,void* parameter);
  //文件服务连接
  static void connectionHandler(IedServer self, ClientConnection connection, bool connected, void* parameter);
  //文件处理
  static MmsError fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service, const char* localFilename, const char* otherFilename);

 private:
  std::shared_ptr<IEC61850ResourceManager> resourceManager;
  //列表存放推送上来的测点数据
  std::list<SpotValue> spotlist;
  //被监控的南向设备，北向与平台断连，这些也会停采
  std::vector<std::string> monitDevices;
  //被监控设备访问锁
  std::mutex monitDevicesMutex;
  //被监控设备状态
  // bool boardflag;
  std::string lastdevices;
  //配置
  std::shared_ptr<TNorthOption> m_option;
  // ied服务器
  std::mutex m_mutexServer;
  IedServer iserver;
  //ied模型
  IedModel* imodel=nullptr;
  //mms服务器
  MmsServer mms_server;
  //队列锁
  std::mutex m_mutex;
  //线程对象
  std::thread m_threadRun;

  std::thread m_threadMonit;
  std::thread m_threadNotify;
  //线程控制
  std::atomic<bool> m_run;
<<<<<<< HEAD
=======
  // bool m_run;
>>>>>>> fb4808560938fffc1fdab7c587ae7c2be8e864e0
  bool importFlag;  //导入标志位，如果导入了配置文件置为1，启动或重启后置为0
};

}  // namespace xboard

}  // namespace xbrother
