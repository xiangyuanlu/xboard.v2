//管理RID-OID~Value映射关系
#pragma once

#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "shared_resource/shared_resource_manager.h"
#include "snmpdef/mib_define.h"
#include "snmpdef/snmp_conf.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;

class MibManager : public IResourceObserver {
 public:
  MibManager();
  ~MibManager();
  /************************************************管理******************/

  bool Init(const std::shared_ptr<SnmpConf>& cfg);

  bool NeedUpdate(bool defaultRule);
  bool UpdateOption(bool defaultRule, const std::string& systemName);

  void AsyncUpdate(const std::string& flag = "load");

  void WaitResource();
  void IgnoreResource();

  /*************************************************资源******************/

  bool CheckUpdateFile();

  bool CheckFileAndLoad(std::string& result);

  void OnPostResource(const std::string& str);
  void OnDeviceDeleted(const std::string& rid);

  /**************************************************值******************/

  void ProcessSpotValue(
      const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  bool Empty();

  bool ExistOID(const std::string& oid);
  bool ExistOID(const std::string& oid,
                std::unordered_map<std::string, MibValue>::iterator& valueIt);

  std::string GetWriteRID(const std::string& oid);

  std::unordered_map<std::string, MibValue>::iterator GetNextIt(
      const std::string& oid);

  std::variant<int, std::string> GetValue(
      const std::unordered_map<std::string, MibValue>::iterator& valueIt);

 protected:
  void OnUpdate(const nlohmann::json& resource, const std::string& flag) final;

 private:
  void Update(const std::string& flag);
  const nlohmann::json& ToughlyGetResource(const std::string& flag, int total,
                                           bool& result);
  void UpdateResouce(const nlohmann::json& resource, const std::string& flag);

  nlohmann::json GetMapper();
  void SaveMapper(const nlohmann::json& mapper);

  void AddExportTask();
  void ExportResource(const std::string& flag = "default");

  bool ParseResource(const nlohmann::json& resJson);

  bool ParseResource(const nlohmann::json& resJson,
                     std::unordered_map<std::pair<std::string, std::string>,
                                        std::string, hash_pair>& mapper);

  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);

  uint32_t ResourceCount(const nlohmann::json& resJson);

  void ResetResource();

 private:
  // rid-oid映射关系，用于更新值
  std::unordered_map<std::string, std::string> m_ridOid;
  // oid-value快照,只写value设置为unknownErrorValue
  std::unordered_map<std::string, MibValue> m_oidValueSnap;

  bool m_defaultOID;                //使用默认R-O规则
  std::atomic<bool> m_close;        //关闭，停止所有活动
  std::atomic<bool> m_latestFile;   //点表中存储了最新的资源
  std::atomic<bool> m_validExport;  //需要重新导出点表

  std::shared_mutex m_mtxResource;  //读写R-O-V互斥量
  std::mutex m_mtxAllFile;          //映射表互斥量
  std::mutex m_mtxDefaultFile;  //默认点表互斥量,总是和映射表一起使用
  std::mutex m_mtxDIYFile;          //自定义点表互斥量
  std::mutex m_mtxNoEmptyResource;  // R-O-V非空互斥量

  std::condition_variable m_noEmptyResource;  // R-O-V非空条件变量
  std::condition_variable m_overDueFile;  //默认点表文件过期条件变量

  std::thread resourceThread;  //主动更新资源线程，包含加载和下载

  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<SnmpConf> m_cfg;
};

}  // namespace xboard
}  // namespace xbrother
