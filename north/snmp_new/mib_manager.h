//管理RID-OID~Value映射关系
#pragma once

#include <robin_hood.h>

#include <variant>

#include "pkg/shared_resource/shr_center.h"
#include "snmpdef/snmp_conf.h"
#include "snmpdef/snmp_define.h"

namespace xbrother {
namespace xboard {

class MibManager : public resource::IResourceSubscriber {
 public:
  MibManager();
  ~MibManager();
  /************************************************管理******************/

  bool Init(const std::shared_ptr<SnmpConf>& cfg);

  bool CheckUpdate(bool defaultRule);
  void Update(const std::string& flag = SNMP_UPDATE_ALL);

  void WaitResource();
  void Flush();
  inline bool Closed() { return m_close; }

  inline void OnDIYTableUpdate() { m_diyResourceOverdue = true; }

  /**************************************************值******************/

  void ProcessSpotValue(const std::shared_ptr<SpotValue>& boardInfo,
                        const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  bool Empty();

  bool ExistOID(const std::string& oid, robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt);

  bool GetWriteRID(const std::string& oid, std::string& ridResult);

  robin_hood::unordered_map<std::string, MibValue>::iterator GetNextIt(const std::string& oid);

  std::variant<int, std::string> GetValue(const robin_hood::unordered_map<std::string, MibValue>::iterator& valueIt);

  bool GetValue(const std::string& oid, std::variant<int, std::string>& result);

 protected:
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

 private:
  void SetDefaultTableOverdue();
  void UpdateResouce(const nlohmann::json& resource, const std::string& flag);
  void UpdateStaticResource();

  bool ParseResource(const nlohmann::json& resJson);
  bool ParseResource(const nlohmann::json& resJson, DelegateRID2OIDMap& mapper);

  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);

  void ResetResource();

  bool WithMsg(const std::string& flag);

 private:
  // rid-oid映射关系，用于更新值
  robin_hood::unordered_map<std::string, std::string> m_ridOid;
  // oid-value快照,只写value设置为unknownErrorValue
  robin_hood::unordered_map<std::string, MibValue> m_oidValueSnap;

  std::atomic<bool> m_defaultOID;          //使用默认R-O规则
  std::atomic<bool> m_diyResourceOverdue;  //正在使用最新的自定义点表
  std::atomic<bool> m_close;               //关闭，停止处理资源更新

  std::shared_mutex m_mtxResource;  //读写R-O-V互斥量
  std::mutex m_mtxNoEmptyResource;  // R-O-V非空互斥量

  std::condition_variable m_noEmptyResource;  // R-O-V非空条件变量

  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<SnmpConf> m_cfg;
};

}  // namespace xboard
}  // namespace xbrother
