//管理RID-REG~Value映射关系
#pragma once

#include <variant>

#include "modbusdef/modbus_conf.h"
#include "modbusdef/modbus_define.h"
#include "pkg/shared_resource/shr_center.h"
#include "third_party/modbus/inc/common/modbus-tcp.h"

namespace xbrother {
namespace xboard {

class RegManager : public resource::IResourceSubscriber {
 public:
  RegManager();
  ~RegManager();
  /************************************************管理******************/

  typedef std::unordered_map<std::shared_ptr<RegFunCode>, RegValue,
                             RegFunCode::Hash, RegFunCode::Equal>
      RegValueSnap;

  typedef std::unordered_map<std::string, std::shared_ptr<RegFunCode>>
      RidRegMap;

  bool Init(const std::shared_ptr<ModbusConf>& cfg);

  bool CheckUpdate(bool defaultRule);
  void Update(const std::string& flag = MODBUS_UPDATE_ALL);

  void WaitResource();
  void Flush();
  inline bool Closed() { return m_close; }

  inline void OnDIYTableUpdate() { m_diyResourceOverdue = true; }

  /**************************************************值******************/

  void ProcessSpotValue(
      const std::shared_ptr<SpotValue>& boardInfo,
      const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  bool Empty();

  bool ExistREG(uint16_t reg, RegValueSnap::iterator& valueIt);

  bool GetWriteRID(uint16_t reg, std::string& ridResult);

  RegValueSnap::iterator GetNextIt(uint16_t reg);

  std::variant<int, std::string> GetValue(
      const std::unordered_map<std::string, RegValue>::iterator& valueIt);

  bool GetValue(const ModbusRequest& reg,
                std::array<uint16_t, MODBUS_TCP_MAX_ADU_LENGTH>& response);

 protected:
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

 private:
  void SetDefaultTableOverdue();
  void UpdateResouce(const nlohmann::json& resource, const std::string& flag);
  void UpdateStaticResource();

  bool ParseResource(const nlohmann::json& resJson);
  bool ParseResource(const nlohmann::json& resJson, DelegateRID2REGMap& mapper);

  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);

  void ResetResource();

  bool WithMsg(const std::string& flag);

  uint16_t GetRegOnDefaultRule();

 private:
  // rid-oid映射关系，用于更新值
  RidRegMap m_ridReg;
  // reg-value快照,只写value设置为unknownErrorValue

  RegValueSnap m_regValueSnap;

  std::atomic<bool> m_defaultReg;          //使用默认R-O规则
  std::atomic<bool> m_diyResourceOverdue;  //正在使用最新的自定义点表
  std::atomic<bool> m_close;               //关闭，停止处理资源更新

  std::shared_mutex m_mtxResource;  //读写R-O-V互斥量
  std::mutex m_mtxNoEmptyResource;  // R-O-V非空互斥量

  std::condition_variable m_noEmptyResource;  // R-O-V非空条件变量

  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<ModbusConf> m_cfg;

  // 默认规则下，只推送板载IO，此时自动分配寄存器，连续递增，记录可以地址号，已经分配的最大地址+1
  uint16_t m_nextReg;
};

}  // namespace xboard
}  // namespace xbrother
