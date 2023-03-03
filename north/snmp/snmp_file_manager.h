//管理资源文件

#pragma once
#include <atomic>
#include <nlohmann/json.hpp>

#include "snmpdef/snmp_define.h"
namespace xbrother {
namespace xboard {

class SnmpFileManager {
 public:
  SnmpFileManager();
  ~SnmpFileManager() = default;

  inline const std::string& GetExportFilePath(const std::string& param) {
    return param == SNMP_EXPORT ? m_defaultPath : m_diyPath;
  }
  inline const std::string& GetImportFilePath() { return m_tempPath; }

  inline void SetDefaultOverdue() { m_defaultOverdue = true; }
  inline void StopExport() { m_validExport = false; }

  bool DefaultFileAvailable();
  bool DIYFileAvailable();

  bool CheckTempFile(std::string& resultMsg);
  void ClearTempFile();

  nlohmann::json GetDefaultMapper();
  void SaveDefaultMapper(const nlohmann::json& mapper);

  DelegateRID2OIDMap GetDIYMapper();
  void UpdateDIYFile();

 private:
  void AddExportTask();
  void UpdateDefaultFile();
  uint32_t ResourceCount(const nlohmann::json& resJson);

 private:
  //默认资源表、自定义资源表、自定义临时表路径、默认映射表
  std::string m_defaultPath, m_diyPath, m_tempPath, m_defaultMapperPath;
  //导出点表动作合法(用于异常情况提前关闭生成点表行为，如提前关闭北向、导出文件同时更新资源)
  std::atomic<bool> m_validExport;
  std::atomic<bool> m_defaultOverdue;  //默认点表需要更新

  //默认规则映射总表互斥量
  std::mutex m_mtxDefaultMapper;
  //自定义资源表互斥量(默认资源表只在导出时使用，不涉及多线程)
  std::mutex m_mtxDIYMapper;
};

}  // namespace xboard
}  // namespace xbrother
