#include "modbus_file_manager.h"

#include <malloc.h>
#include <unistd.h>

#include <fstream>

#include "internal/pkg/proto/common/common.pb.h"
#include "modbus_center.h"
#include "modbus_file.h"
#include "pkg/shared_resource/shr_center.h"
#include "pkg/util/msg_manager.h"
#include "pkg/util/sys_util/x_instruction.h"
#include "third_party/xpack/json.h"

namespace xbrother {
namespace xboard {

using defer = std::shared_ptr<void>;
using namespace util;
using internal::pkg::proto::common::ProgressMsg;

//初始条件下需要重新导出默认点表
ModbusFileManager::ModbusFileManager()
    : m_exporting(false),
      m_defaultOverdue(true),
      m_diyFileProvided(false),
      m_diyFileUpload(false) {
  const std::unique_ptr<ModbusConf>& cfg =
      ModbusCenter::GetInstance().GetModbusConf();
  m_defaultPath = cfg->fileConf.ModbusHome + cfg->fileConf.defaultFile;
  m_diyPath = cfg->fileConf.ModbusHome + cfg->fileConf.diyFile;
  m_tempPath = cfg->fileConf.ModbusHome + cfg->fileConf.tempFile;
  m_defaultMapperPath = cfg->fileConf.ModbusHome + cfg->fileConf.defaultMapper;
  m_diyMapperPath = cfg->fileConf.ModbusHome + cfg->fileConf.diyMapper;
}

/**
 * @brief 检查默认资源表状态
 *
 * @return true 文件已经是最新的，可以直接使用s
 * @return false 需要更新或正在更新
 */
bool ModbusFileManager::DefaultFileAvailable() {
  if (!m_exporting.load()) {
    m_exporting = true;
    MsgManager<ProgressMsg>::GetInstance().Remove(MODBUS_EXPORT, true);
    auto msgQueue =
        MsgManager<ProgressMsg>::GetInstance().AddQueue(MODBUS_EXPORT);
    ProgressMsg msg;
    msg.set_total(2);
    msg.set_current(0);
    msg.set_status(MsgStatus::Loading);
    msg.set_msg("等待更新文件");
    if (msgQueue != nullptr) {
      msgQueue->Push(msg);
    } else {
      Error("there is no msgQueue for {}", "MODBUS_EXPORT");
    }
    ModbusCenter::GetInstance().AddAsyncExportTask();
    //正在导出资源表，尚未完成
    return false;
  } else {
    return true;
  }
}

bool ModbusFileManager::DIYFileAvailable() {
  if (!m_exporting.load()) {
    m_exporting = true;
    MsgManager<ProgressMsg>::GetInstance().Remove(MODBUS_EXPORT_DIY, true);
    auto msgQueue =
        MsgManager<ProgressMsg>::GetInstance().AddQueue(MODBUS_EXPORT_DIY);
    ProgressMsg msg;
    msg.set_total(2);
    msg.set_current(0);
    msg.set_status(MsgStatus::Loading);
    msg.set_msg("等待更新文件");
    if (msgQueue != nullptr) {
      msgQueue->Push(msg);
    } else {
      Error("there is no msgQueue for {}", "MODBUS_EXPORT_DIY");
    }
    ModbusCenter::GetInstance().AddAsyncExportTask(true);
    //正在导出资源表，尚未完成
    return false;
  } else {
    return true;
  }
}

bool ModbusFileManager::CheckTempFile(std::string& resultMsg) {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  if (!ModbusFile::Valid(m_diyPath, resultMsg)) {
    //失败，将临时文件删除
    unlink(m_diyPath.c_str());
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
  return ModbusFile::GetDefaultMapper(m_defaultMapperPath);
}

void ModbusFileManager::SaveDefaultMapper(const nlohmann::json& mapper) {
  std::lock_guard<std::mutex> lock(m_mtxDefaultMapper);
  return ModbusFile::SaveMapper(m_defaultMapperPath, mapper);
}

void ModbusFileManager::SaveDiyMapper(const nlohmann::json& mapper) {
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  return ModbusFile::SaveMapper(m_diyMapperPath, mapper);
}

void ModbusFileManager::SaveCfg(const std::string& cfg,
                                const std::string& path) {
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  std::ofstream ofStream(path);
  ofStream.write(cfg.c_str(), cfg.size());
  ofStream.close();
  Info("save cfg in file {}", path);
}

nlohmann::json ModbusFileManager::GetDIYMapper() {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  return ModbusFile::GetDIYMapper(m_diyMapperPath);
}

RidToReg ModbusFileManager::GetDIYUploadMapper() {
  defer _{nullptr, [&](auto&&) { malloc_trim(0); }};
  std::lock_guard<std::mutex> lock(m_mtxDIYMapper);
  return ModbusFile::GetDIYMapperByExcel(m_diyPath);
}

//检查是否需要更新显示的点表名称
//同时从临时文件加载自定义点表文件或清理目录
bool ModbusFileManager::UpdateMetricMapName(const std::string& submitName,
                                          const std::string& targetName,
                                          bool useDIYRule) {
  if (submitName != "请先上传点表") {
    if (useDIYRule) {
      m_diyFileUpload = true;
      const std::unique_ptr<ModbusConf>& cfg =
          ModbusCenter::GetInstance().GetModbusConf();
      UpdateDIYFile();
      //持久化应用配置
      std::string cfgFilePath;
      try {
        cfg->fileConf.uploadDiyfile = "upload";
        auto cfgJson = xpack::json::encode(*cfg);
        cfgFilePath =
#if defined(__x86_64)
            "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/"
            "ModbusTCPNorth/"
            "config.json";
#else
            "/xbrother/app/xtemplate/norths/ModbusTCPNorth/config.json";
#endif
        SaveCfg(cfgJson, cfgFilePath);
      } catch (const std::exception& e) {
        Error("decode cfg json {} catch exception {}", cfgFilePath, e.what());
        return false;
      }
    } else {
      ClearTempFile();
    }
    return true;
  }
  ClearTempFile();
  return false;
}

//从临时文件加载自定义点表文件，返回加载是否成功
void ModbusFileManager::UpdateDIYFile() {
  std::lock_guard<std::mutex> locker(m_mtxUpdateDiy);
  std::string cmd;
  int ret;
  if (m_diyFileUpload) {
    ModbusCenter::GetInstance().GetRegManager()->OnDIYTableUpdate();
    m_diyFileProvided = true;
    std::shared_ptr<CBlockQueue<ProgressMsg>> msgQueue;
    MsgManager<ProgressMsg>::GetInstance().GetQueue(MODBUS_EXPORT_DIY,
                                                    msgQueue);
    ProgressMsg finshMsg;
    finshMsg.set_total(2);
    finshMsg.set_current(2);
    finshMsg.set_status(MsgStatus::Finished);
    finshMsg.set_msg("更新文件完毕");
    if (msgQueue != nullptr) {
      msgQueue->Push(finshMsg);
    } else {
      Error("there is no msgQueue for {}", "MODBUS_EXPORT_DIY");
    }
  } else if (!m_diyFileUpload) {
    UpdateMapper(true);
    ModbusCenter::GetInstance().GetRegManager()->OnDIYTableUpdate();
    m_diyFileProvided = true;
  }
  m_exporting = false;
}

void ModbusFileManager::UpdateDefaultFile() {
  UpdateMapper(false);
  m_exporting = false;
}

void ModbusFileManager::UpdateMapper(bool isDiy) {
  pthread_setname_np(pthread_self(), "modbus_export");

  do {
    if (!ModbusCenter::GetInstance().UpdateResource(
            isDiy ? MODBUS_EXPORT_DIY : MODBUS_EXPORT,
            MODBUS_EXPORT_DEFAULT_STEP))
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
        if (!isDiy) {
          MsgManager<ProgressMsg>::GetInstance().AddLastMsg(MODBUS_EXPORT, msg);
        } else {
          MsgManager<ProgressMsg>::GetInstance().AddLastMsg(MODBUS_EXPORT_DIY,
                                                            msg);
        }
        break;
      }
    } else {
      Error("modbus check system memory failed, system may not support it");
    }
    if (!isDiy) {
      ModbusCenter::GetInstance().GetRegManager()->ParseResource(resJson);
      ModbusFile::SaveResource(m_defaultPath, m_defaultMapperPath, true,
                               resJson, isDiy);
      MsgManager<ProgressMsg>::GetInstance().Remove(MODBUS_EXPORT, false);
    } else {
      ModbusCenter::GetInstance().GetRegManager()->ParseResource(resJson, true);
      ModbusFile::SaveResource(m_diyPath, m_diyMapperPath, true, resJson,
                               isDiy);
      MsgManager<ProgressMsg>::GetInstance().Remove(MODBUS_EXPORT_DIY, false);
    }
    std::shared_ptr<CBlockQueue<ProgressMsg>> msgQueue;
    MsgManager<ProgressMsg>::GetInstance().GetQueue(
        isDiy ? MODBUS_EXPORT_DIY : MODBUS_EXPORT, msgQueue);
    ProgressMsg finshMsg;
    finshMsg.set_total(2);
    finshMsg.set_current(2);
    finshMsg.set_status(MsgStatus::Finished);
    finshMsg.set_msg("更新文件完毕");
    if (msgQueue != nullptr) {
      msgQueue->Push(finshMsg);
    } else {
      Error("there is no msgQueue for {}",
            isDiy ? "MODBUS_EXPORT_DIY" : "MODBUS_EXPORT");
    }
  } while (0);

  malloc_trim(0);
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