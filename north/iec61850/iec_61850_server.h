#pragma once

#include <atomic>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unordered_map>
#include <map>
#include <time.h>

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
// struct Iecconfig {
// 	std::string xlsx_path;
// 	std::string cfg_path;
// 	std::string log_path;
// 	std::string TCPport;

// 	XPACK(O(xlsx_path,cfg_path,log_path,TCPport));
// };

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
  bool Init();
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
  //推送测点数据
  void PushValue(const std::list<SpotValue>& s_list);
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
  //获取datamap文件地址
  std::string getDataMapFilePath();

 private:
  //工具函数

  // //加载路径配置文件
  // bool Loadconfig(const std::string& config_file);
  //遥测更新函数
  bool updataYC(const std::string& ref,const std::string& value);
  //遥信更新函数
  bool updataYX(const std::string& ref,bool val_bool);
  // //解析映射表格文件
  // bool ParseXlsx(const std::string& filepath);
  // bool readSheet(OpenXLSX::XLWorksheet &sheet);
  // //字符串替换
  // std::string MakeString(const std::string& str);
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
  // std::shared_ptr<Iecconfig> cfg;
  //列表存放推送上来的测点数据
  std::list<SpotValue> spotlist;
  // //映射表地址
  // std::string xlsx_path;
  // std::string cfg_path;
  // //文件服务日志地址
  // std::string log_path;
  // int tcpPort;
  // //映射表
  // std::vector<std::unordered_map<std::string,std::string>> ref_resource_map;
  // //数据引用对应resourceID，数据引用唯一
  // std::vector<std::map<std::string,std::vector<std::string>>>
  // resource_ref_map;
  // //resourceID对应数据引用，多个数据引用数据来源可能是同一个测点
  // std::unordered_map<std::string,bool> ref_symbol_map;
  // //遥信量符号是否取反，AU02南向设备正常为1，61850里告警为1
  // std::unordered_map<std::string,std::string> ref_link_map;
  // //监控单元告警与总告警关联map std::unordered_map<std::string,std::string>
  // link_model_map;          //关联模式map

  //配置
  std::shared_ptr<TNorthOption> m_option;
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
