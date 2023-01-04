#pragma once

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "mib_manager.h"
#include "snmp_service.h"

namespace xbrother {
namespace xboard {
using internal::pkg::proto::common::ProgressMsg;
using internal::pkg::proto::north::XnorthOption;
//负责调度
class SnmpCenter {
  friend class SnmpService;

 public:
  //单例
  static SnmpCenter& GetInstance() {
    static SnmpCenter instance;
    return instance;
  }
  SnmpCenter(const SnmpCenter&) = delete;
  SnmpCenter& operator=(const SnmpCenter&) = delete;

 public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int StartOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int RefreshOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  //实际上已弃用，改用XnorthOption中的enable字段
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  //实际上不支持删除和释放
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                      const std::string& params, std::string& result);

 private:
  SnmpCenter();
  int Stop();

  int StartValueThread();
  void StopValueThread();
  //从平台收取测点值 单独线程
  void RecvSpotValue();

 private:
  //交由mibmanager更新测点值
  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  bool LoadFile(std::string& resultMsg);
  bool GetFileStatus(const std::string params, std::string& result,
                     int& statusCode);
  bool GetCurrentMsg(const std::string& id, std::string& res);

  void OnDeviceDeleted(const std::string& params);
  void OnPostResource(const std::string& params);

  INorthPlatform* m_pl;                            //框架回调指针
  std::shared_ptr<MibManager> m_mibManager;        // mib控制器
  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // spotvalue缓存
  std::shared_ptr<SnmpConf> m_cfg;                 //配置
  std::thread m_valueThread;                       // spotvalue处理线程
  std::atomic<bool> m_runFlag;  //整个snmp北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother
