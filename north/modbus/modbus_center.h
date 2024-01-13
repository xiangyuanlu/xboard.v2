#pragma once
#include <thread>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "mib_manager.h"
#include "pkg/util/log/log.h"
#include "modbus_file_manager.h"
#include "modbus_service.h"
#include "modbusdef/modbus_conf.h"

namespace xbrother {
namespace xboard {
using internal::pkg::proto::common::ProgressMsg;
using internal::pkg::proto::north::XnorthOption;

//负责调度
class ModbusCenter {
  friend class ModbusService;

 public:
  //单例
  static ModbusCenter& GetInstance() {
    static ModbusCenter instance;
    return instance;
  }
  ModbusCenter(const ModbusCenter&) = delete;
  ModbusCenter& operator=(const ModbusCenter&) = delete;

 public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int StartOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);
  //实际上已弃用，改用XnorthOption中的enable字段
  int GetOptionStatus(const XnorthOption& option, std::string& status);
  //实际上不支持删除和释放
  int DeleteOption(const XnorthOption& option);
  int FreeNorth();

  int AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                      std::string& result);

 public:
  //通知SHRCenter更新全量资源
  bool UpdateResource(const std::string& flag, int totalStep);

  inline const std::shared_ptr<MibManager>& GetMibManager() { return m_mibManager; }
  inline const std::shared_ptr<ModbusFileManager>& GetFileManager() { return m_fileManager; }
  inline std::shared_ptr<StaticValueMap>& GetStaticValueMap() { return m_staticValueMap; }
  inline const std::shared_ptr<ModbusConf>& GetModbusConf() { return m_cfg; }

  void AddAsyncExportTask();

 private:
  ModbusCenter();
  int Stop();

  int StartValueThread();
  void StopValueThread();
  //从平台收取测点值 单独线程
  void RecvSpotValue();

 private:
  //交由mibmanager更新测点值
  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
    m_mibManager->ProcessSpotValue(boardInfo, spotValues);
  }

  void AddAsyncUpdateResourceTask(const std::string& flag);

  bool FileAvailable(const std::string params, std::string& result, int& statusCode);
  bool GetCurrentMsg(const std::string& id, std::string& res);

  INorthPlatform* m_pl;  //框架回调指针

  std::shared_ptr<ModbusFileManager> m_fileManager;    // 文件管理
  std::shared_ptr<StaticValueMap> m_staticValueMap;  //静态资源map
  std::shared_ptr<ModbusConf> m_cfg;                   //配置

  std::string m_id;  //北向ID,用于防止前端莫名其妙在已有modbus的时候重复创建
  std::shared_ptr<xbrother::IQueue> m_valueQueue;  // spotvalue缓存

  std::thread m_valueThread;  // spotvalue处理线程
  //资源线程。全量测点值更新和导出点表使用同一线程，防止系统过载
  std::thread m_resourceThread;
  std::atomic<bool> m_runFlag;  //m_runFlag整个modbus北向的运行状态
};

}  // namespace xboard
}  // namespace xbrother
