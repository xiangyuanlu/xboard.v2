#include "modbus_file_manager.h"

#include <malloc.h>

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "pkg/shared_resource/shr_center.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/sys_util/x_instruction.h"
#include "modbus_center.h"

namespace xbrother {
namespace xboard {

using defer = std::shared_ptr<void>;
using namespace util;
using internal::pkg::proto::common::ProgressMsg;

//初始条件下需要重新导出默认点表
ModbusFileManager::ModbusFileManager()
    : m_validExport(false), m_defaultOverdue(true), m_diyFileProvided(false) {
  const std::shared_ptr<ModbusConf>& cfg =
      ModbusCenter::GetInstance().GetModbusConf();
  m_defaultPath = cfg->fileConf.ModbusHome + cfg->fileConf.defaultFile;
  m_diyPath = cfg->fileConf.ModbusHome + cfg->fileConf.diyFile;
  m_tempPath = cfg->fileConf.ModbusHome + cfg->fileConf.tempFile;
  m_defaultMapperPath = cfg->fileConf.ModbusHome + cfg->fileConf.defaultMapper;
}

/**
 * @brief 检查默认资源表状态
 *
 * @return true 文件已经是最新的，可以直接使用
 * @return false 需要更新或正在更新
 */
bool ModbusFileManager::DefaultFileAvailable() {
  if (m_defaultOverdue) {
    if (!m_validExport) {
      m_validExport = true;
      ModbusCenter::GetInstance().AddAsyncExportTask();
    }
    //正在导出资源表，尚未完成
    return false;
  }
  return true;
}

//每次检查(应用)时，重置m_diyFileProvided的状态
//当回显自定义文件名时，检查m_diyFileProvided
bool ModbusFileManager::DIYFileAvailable() {
  std::lock_guard<std::mutex> locker(m_mtxDIYMapper);
  m_diyFileProvided = MibFile::Exist(m_diyPath);
  return m_diyFileProvided;
}

bool ModbusFileManager::CheckTempFile(std::string& resultMsg) {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  if (!MibFile::Valid(m_tempPath, resultMsg)) {
    //失败，将临时文件删除
    unlink(m_tempPath.c_str());
    resultMsg += " 该点表将不会生效";
    return false;
  }
  return true;
}

void ModbusFileManager::ClearTempFile() {
  Info("modbus delete overdue temp file: {}", m_tempPath);
  unlink(m_tempPath.c_str());
}

nlohmann::json ModbusFileManager::GetDefaultMapper() {
  std::lock_guard<std::mutex> lock(m_mtxDefaultMapper);
  return MibFile::GetDefaultMapper(m_defaultMapperPath);
}

void ModbusFileManager::SaveDefaultMapper(const nlohmann::json& mapper) {
  std::lock_guard<std::mutex> lock(m_mtxDefaultMapper);
  return MibFile::SaveMapper(m_defaultMapperPath, mapper);
}

DelegateRID2OIDMap ModbusFileManager::GetDIYMapper() {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  return MibFile::GetDIYMapper(m_diyPath);
}

//检查是否需要更新显示的点表名称
//同时从临时文件加载自定义点表文件或清理目录
bool ModbusFileManager::UpdateMetricMapName(const std::string& submitName,
                                          const std::string& targetName,
                                          bool useDIYRule) {
  if (submitName != targetName && submitName != "请先上传点表") {
    if (useDIYRule) {
      UpdateDIYFile();
    } else {
      ClearTempFile();
    }
    return true;
  }
  ClearTempFile();
  return false;
}

//从临时文件加载自定义点表文件，返回加载是否成功
bool ModbusFileManager::UpdateDIYFile() {
  std::lock_guard<std::mutex> locker(m_mtxDIYMapper);
  std::string cmd = "mv " + m_tempPath + " " + m_diyPath;
  if (0 == system(cmd.c_str())) {
    m_diyFileProvided = true;
    ModbusCenter::GetInstance().GetMibManager()->OnDIYTableUpdate();
    return true;
  };
  return false;
}

void ModbusFileManager::UpdateDefaultFile() {
  if (!m_validExport) return;
  pthread_setname_np(pthread_self(), "modbus_export");

  do {
    if (!ModbusCenter::GetInstance().UpdateResource(SNMP_EXPORT,
                                                  SNMP_EXPORT_DEFAULT_STEP))
      break;
    const auto& resJson = resource::SHRCenter::GetInstance().GetResource();

    uint32_t availableMem;
    if (util::GetSysAvailableMem(availableMem)) {
      //大致估计导出文件需要占用的内存，防止内存不足崩溃
      double needMem = 1.25 * ResourceCount(resJson);
      double available = 0.8 * availableMem;
      if (needMem > available) {
        Error("modbus check system memory: available~{}k, need~{}k", available,
              needMem);
        ProgressMsg msg;
        msg.set_total(1);
        msg.set_current(1);
        msg.set_status(MsgStatus::Disabled);
        msg.set_msg("系统可用内存不足！");
        MsgManager<ProgressMsg>::GetInstance().AddLastMsg(SNMP_EXPORT, msg);
        break;
      }
    } else {
      Error("modbus check system memory failed, system may not support it");
    }
    MibFile::SaveResource(m_defaultPath, m_defaultMapperPath, m_validExport,
                          resJson,
                          ModbusCenter::GetInstance().GetStaticValueMap());
    MsgManager<ProgressMsg>::GetInstance().Remove(SNMP_EXPORT, false);
    //正常退出，才更新文件是否最新的状态
    if (m_validExport) m_defaultOverdue = false;
  } while (0);

  malloc_trim(0);
  m_validExport = false;
}

//获取资源（设备+测点）数量
uint32_t ModbusFileManager::ResourceCount(const nlohmann::json& resJson) {
  uint32_t res = 0;
  try {
    for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
      //设备类型
      const nlohmann::json& resourceGroup = resJson[i];
      //设备数+设备数*测点数
      res += ((int)resourceGroup["spot_count"] + 1) *
             (int)resourceGroup["device_count"];
    }
  } catch (const std::exception& e) {
    Error("get ResourceCount from resource error:", e.what());
  }
  return res;
}

}  // namespace xboard
}  // namespace xbrother