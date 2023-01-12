//管理RID-OID~Value映射关系
#pragma once

#include <robin_hood.h>

#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "pkg/shared_resource/shr_center.h"
#include "snmpdef/mib_define.h"
#include "snmpdef/snmp_conf.h"

namespace xbrother {
namespace xboard {

using internal::pkg::proto::common::ProgressMsg;

class MibManager : public resource::IResourceSubscriber {
 public:
  MibManager();
  ~MibManager();
  /************************************************管理******************/

  bool Init(const std::shared_ptr<SnmpConf>& cfg);

  bool NeedUpdate(bool defaultRule);
  bool UpdateOption(bool defaultRule, const std::string& systemName);

  void AsyncUpdate(const std::string& flag = SNMP_UPDATE_ALL);

  void WaitResource();
  void IgnoreResource();

  /*************************************************资源******************/

  bool CheckUpdateFile();
  bool CheckFileAndLoad(std::string& result);

  /**************************************************值******************/

  void ProcessSpotValue(
      const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  bool Empty();

  bool ExistOID(const std::string& oid);
  bool ExistOID(
      const std::string& oid,
      robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt);

  std::string GetWriteRID(const std::string& oid);

  robin_hood::unordered_map<std::string, MibValue>::iterator GetNextIt(
      const std::string& oid);

  std::variant<int, std::string> GetValue(
      const robin_hood::unordered_map<std::string, MibValue>::iterator&
          valueIt);

 protected:
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

 private:
  void OnOverDue();
  void Update(const std::string& flag);
  bool ToughlyUpdateResource(const std::string& flag, int totalStep);
  void UpdateResouce(const nlohmann::json& resource, const std::string& flag);

  nlohmann::json GetDefaultMapper();
  delegateRID2OIDMap GetDIYMapper();
  void SaveMapper(const nlohmann::json& mapper);

  void AddExportTask();
  void ExportResource();

  bool ParseResource(const nlohmann::json& resJson);

  bool ParseResource(const nlohmann::json& resJson, delegateRID2OIDMap& mapper);

  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);

  uint32_t ResourceCount(const nlohmann::json& resJson);

  void ResetResource();

  bool WithMsg(const std::string& flag);

 private:
  // rid-oid映射关系，用于更新值
  robin_hood::unordered_map<std::string, std::string> m_ridOid;
  // oid-value快照,只写value设置为unknownErrorValue
  robin_hood::unordered_map<std::string, MibValue> m_oidValueSnap;

  bool m_defaultOID;          //使用默认R-O规则
  std::atomic<bool> m_close;  //关闭，停止所有活动,暂未真正使用
  std::atomic<bool> m_latestFile;   //点表中存储了最新的资源
  std::atomic<bool> m_validExport;  //需要重新导出点表

  std::shared_mutex m_mtxResource;  //读写R-O-V互斥量
  std::mutex m_mtxAllFile;          //默认映射表互斥量
  std::mutex m_mtxDIYFile;          //自定义点表互斥量
  std::mutex m_mtxNoEmptyResource;  // R-O-V非空互斥量

  std::condition_variable m_noEmptyResource;  // R-O-V非空条件变量

  std::thread resourceThread;  //主动更新资源线程，包含加载和下载

  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<SnmpConf> m_cfg;
};

}  // namespace xboard
}  // namespace xbrother
