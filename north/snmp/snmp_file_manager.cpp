#include "snmp_file_manager.h"

#include "internal/pkg/proto/common/common.pb.h"
#include "mib_file.h"
#include "pkg/shared_resource/shr_center.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/sys_util/x_instruction.h"
#include "snmp_center.h"
namespace xbrother {
namespace xboard {

using namespace util;
using internal::pkg::proto::common::ProgressMsg;

//初始条件下需要重新导出默认点表
SnmpFileManager::SnmpFileManager()
    : m_validExport(false), m_defaultOverdue(true) {
  const std::shared_ptr<SnmpConf>& cfg =
      SnmpCenter::GetInstance().GetSnmpConf();
  m_defaultPath = cfg->fileConf.SNMPHome + cfg->fileConf.defaultFile;
  m_diyPath = cfg->fileConf.SNMPHome + cfg->fileConf.diyFile;
  m_tempPath = cfg->fileConf.SNMPHome + cfg->fileConf.tempFile;
  m_defaultMapperPath = cfg->fileConf.SNMPHome + cfg->fileConf.defaultMapper;
}

/**
 * @brief 检查并准备默认资源表
 *
 * @return true 文件已经是最新的，可以直接使用
 * @return false 需要更新。若尚未开始更新，则开始更新
 */
bool SnmpFileManager::DefaultFileAvailable() {
  if (m_defaultOverdue) {
    if (!m_validExport) {
      m_validExport = true;
      AddExportTask();
    }
    //正在导出资源表，尚未完成
    return false;
  }
  return true;
}

bool SnmpFileManager::DIYFileAvailable() {
  std::lock_guard<std::mutex> locker(m_mtxDIYMapper);
  return MibFile::Exist(m_diyPath);
}

bool SnmpFileManager::CheckTempFile(std::string& resultMsg) {
  int vaildRes = MibFile::Valid(m_tempPath);
  if (vaildRes != FileCode::Valid) {
    //失败，将临时文件删除
    unlink(m_tempPath.c_str());
    resultMsg = MibFile::GetCodeMsg(vaildRes);
    resultMsg += " 该点表将不会生效";
    return false;
  }
  return true;
}

void SnmpFileManager::ClearTempFile() {
  Info("snmp delete overdue temp file: {}", m_tempPath);
  unlink(m_tempPath.c_str());
}

nlohmann::json SnmpFileManager::GetDefaultMapper() {
  std::lock_guard<std::mutex> lock(m_mtxDefaultMapper);
  return MibFile::GetDefaultMapper(m_defaultMapperPath);
}

void SnmpFileManager::SaveDefaultMapper(const nlohmann::json& mapper) {
  std::lock_guard<std::mutex> lock(m_mtxDefaultMapper);
  return MibFile::SaveMapper(m_defaultMapperPath, mapper);
}

DelegateRID2OIDMap SnmpFileManager::GetDIYMapper() {
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  return MibFile::GetDIYMapper(m_diyPath);
}

//从临时文件加载自定义点表文件
void SnmpFileManager::UpdateDIYFile() {
  std::lock_guard<std::mutex> locker(m_mtxDIYMapper);
  std::string cmd = "mv " + m_tempPath + " " + m_diyPath;
  system(cmd.c_str());
}

//异步准备文件
void SnmpFileManager::AddExportTask() {
  if (!m_validExport) return;
  auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(SNMP_EXPORT);
  ProgressMsg msg;
  msg.set_total(1);
  msg.set_current(0);
  msg.set_status(MsgStatus::Loading);
  msg.set_msg("等待更新文件");
  msgQueue->Push(msg);
  std::thread th(&SnmpFileManager::UpdateDefaultFile, this);
  th.detach();
}

void SnmpFileManager::UpdateDefaultFile() {
  pthread_setname_np(pthread_self(), "snmp_export");
  do {
    if (!SnmpCenter::GetInstance().UpdateResource(SNMP_EXPORT,
                                                  SNMP_EXPORT_DEFAULT_STEP))
      break;
    const auto& resJson = resource::SHRCenter::GetInstance().GetResource();

    uint32_t availableMem;
    if (util::GetSysAvailableMem(availableMem)) {
      //大致估计导出文件需要占用的内存，防止内存不足崩溃
      double needMem = 3.5 * ResourceCount(resJson);
      double available = 0.8 * availableMem;
      if (needMem > available) {
        Error("snmp check system memory: available~{}k, need~{}k", available,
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
      Error("snmp check system memory failed, system may not support it");
    }
    MibFile::SaveResource(m_defaultPath, m_defaultMapperPath, m_validExport,
                          resJson,
                          SnmpCenter::GetInstance().GetStaticValueMap());
    MsgManager<ProgressMsg>::GetInstance().Remove(SNMP_EXPORT, false);
    //正常退出，才更新文件是否最新的状态
    if (m_validExport) m_defaultOverdue = false;
  } while (0);

  m_validExport = false;
}

//获取资源（设备+测点）数量
uint32_t SnmpFileManager::ResourceCount(const nlohmann::json& resJson) {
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