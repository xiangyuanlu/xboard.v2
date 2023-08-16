
#include "hnep_file_csv.h"

#include <dirent.h>

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"

#define ONEEVENTSIZE 60
#define ONEHISTORYSIZE 100
namespace xbrother {
namespace xboard {

int HNEPFileCsv::SetParam(const std::string& type, const std::string& param) {
  //
  if (type == "GUID") {
    UpdateGUID(param);
  }
  return SUCCESS_X;
}

bool HNEPFileCsv::ParseParam(const std::string& path) {
  if (!xbrother::util::FileExist(path)) {
    Error("bnorth:{} file config not exst!", path);
    return false;
  }

  nlohmann::json jsCfg;
  std::ifstream file(path);
  if (!file.is_open()) {
    Error("bnorth: file_config parse error!");
    return false;
  }
  file >> jsCfg;
  if (jsCfg.is_discarded() || !jsCfg.contains("fileParam")) {
    Error("bnorth: parse json error");
    return false;
  }
  auto fileParamCfg = jsCfg["fileParam"];
  m_saveFileCfg.basePath = fileParamCfg["path"].get<std::string>();
  m_saveFileCfg.interval = fileParamCfg["interval"].get<int>();
  m_saveFileCfg.saveSize = fileParamCfg["saveSize"].get<int>();
  m_saveFileCfg.splitSize = fileParamCfg["splitSize"].get<int>();
  m_saveFileCfg.expire = fileParamCfg["expire"].get<int>();
  return true;
}

int HNEPFileCsv::UpdateGUID(const std::string& SUID) {
  m_SUID = SUID;
  return SUCCESS_X;
}

void HNEPFileCsv::SaveConf2File(const std::string filePath, const std::string savePath) {
  std::ifstream file(filePath);
  if (!file.is_open()) return;
  nlohmann::json jsCfg;
  file >> jsCfg;
  file.close();
  jsCfg["fileParam"]["path"] = savePath;
  std::cout << "conf:" << jsCfg.dump(4);

  std::ofstream outFile(filePath);
  outFile << jsCfg.dump(4);
  outFile.close();
}

int HNEPFileCsv::Init(const std::string& path, const std::string& SUID) {
  m_SUID = SUID;
  if (!ParseParam(path)) {
    m_saveFileCfg.basePath = "/xbrother/app/xtemplate/norths/HNEPBNorth/HistoryData";
    m_saveFileCfg.expire = 7;
    m_saveFileCfg.saveSize = 256;
    m_saveFileCfg.splitSize = 1024;
    m_saveFileCfg.interval = 100;
    Error("bnorth: {}:file config parse error,use default confing", path);
  }

  //如果插入TF卡则写到TF卡，没有TF则写入默认路径(硬件是Pro)
  // auto TFCardPath = xbrother::util::GetTFCardPath();
  // if (!TFCardPath.empty()) {
  //   std::string strTmp = TFCardPath + "/HNEPBNorth/HistoryData";
  //   if (strTmp != m_saveFileCfg.basePath) {
  //     m_saveFileCfg.basePath = strTmp;
  //     //把TF卡路径写到配置
  //     SaveConf2File(path, strTmp);
  //   }
  // } else if (m_saveFileCfg.basePath.find("/media/mmcblk") != std::string::npos) {
  //   std::string strTmp = "/xbrother/app/xtemplate/norths/HNEPBNorth/HistoryData";
  //   m_saveFileCfg.basePath = strTmp;
  //   SaveConf2File(path, strTmp);
  // }
  Info("bnorth:spot data save to {}", m_saveFileCfg.basePath);

  //初始化文件参数
  InitFileParam();

  //清理过期文件
  RemoveExpireDir();

  return SUCCESS_X;
}

void HNEPFileCsv::InitFileParam() {
  //初始化文件参数
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_alarmFileCfg.filePath = m_saveFileCfg.basePath + "/Alarm/" + m_date;
  m_historyFileCfg.filePath = m_saveFileCfg.basePath + "/Measurement/" + m_date;

  xbrother::util::MakePath(m_alarmFileCfg.filePath);
  xbrother::util::MakePath(m_historyFileCfg.filePath);
  std::string strAlarmIndex = m_alarmFileCfg.filePath + "/AlarmIndex.txt";
  std::ifstream AlarmFile(strAlarmIndex);
  if (AlarmFile.is_open()) {
    std::string line;
    std::getline(AlarmFile, line);
    m_alarmFileCfg.fileIndex = atoi(line.c_str());
    AlarmFile.close();
  }
  std::string strHisPath = m_historyFileCfg.filePath + "/HistoryIndex.txt";
  std::ifstream hisFile(strHisPath);
  if (hisFile.is_open()) {
    std::string line;
    std::getline(hisFile, line);
    m_historyFileCfg.fileIndex = atoi(line.c_str());
    hisFile.close();
  }
  m_alarmFileCfg.insertIndex = 0;
  m_historyFileCfg.insertIndex = 0;
  m_alarmFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_alarmFileCfg.fileIndex) + ".csv";
  m_historyFileCfg.curFile = m_SUID + "_HistoryData" + std::to_string(m_historyFileCfg.fileIndex) + ".csv";
  std::string alarmFileName = m_alarmFileCfg.filePath + "/" + m_alarmFileCfg.curFile;
  std::string historyFileName = m_historyFileCfg.filePath + "/" + m_historyFileCfg.curFile;
  m_alarmFileCfg.curSize = m_alarmFileCfg.totalSize = xbrother::util::GetFileSize(alarmFileName);
  m_historyFileCfg.curSize = m_historyFileCfg.totalSize = xbrother::util::GetFileSize(historyFileName);
}

int HNEPFileCsv::SaveHistory(const std::string& path, const BaseData& data) {
  std::lock_guard<std::mutex> lock(m_mutexHistory);
  auto hnepData = static_cast<const HEEPHistoryData&>(data);
  m_historyFileCfg.buffer << hnepData.Time << "," << hnepData.deviceId << "," << hnepData.SingalID << ","
                          << hnepData.SingalNumber << "," << hnepData.SignalDesc << "," << hnepData.SignalType << ","
                          << hnepData.Value << std::endl;
  m_historyFileCfg.insertIndex++;
  m_historyFileCfg.curSize += m_historyFileCfg.buffer.str().size();
  if (m_historyFileCfg.curSize >= size_t(m_saveFileCfg.saveSize * 1024)) {
    xbrother::util::MakePath(m_historyFileCfg.filePath);
    m_historyFileCfg.curFile = m_SUID + "_HistoryData" + std::to_string(m_historyFileCfg.fileIndex) + ".csv";
    std::string strPath = m_historyFileCfg.filePath + "/" + m_historyFileCfg.curFile;
    std::ofstream out(strPath, std::ios::app | std::ios::binary);
    //给文件一个标题
    if (!xbrother::util::FileExist(strPath)) {
      out << "Time,"
          << "SignalID,"
          << "SignalNumber,"
          << "SigenalDesc,"
          << "SignalType,"
          << "SignalNumber,"
          << "Value" << std::endl;
    }
    out << m_historyFileCfg.buffer.str();
    m_historyFileCfg.totalSize += m_historyFileCfg.buffer.str().size();
    m_historyFileCfg.buffer.str("");
    m_historyFileCfg.curSize = 0;
    out.close();

    //文件分割
    if (m_historyFileCfg.totalSize >= size_t(m_saveFileCfg.splitSize * 1024)) {
      std::string strHistoryPath = m_historyFileCfg.filePath + "/HistoryIndex.txt";
      std::ofstream outIndex(strHistoryPath);
      outIndex << ++m_historyFileCfg.fileIndex;
      m_historyFileCfg.curFile = m_SUID + "_HistoryData" + std::to_string(m_historyFileCfg.fileIndex) + ".csv";
      m_historyFileCfg.insertIndex = 0;
      m_historyFileCfg.totalSize = 0;
    }
  }
  return SUCCESS_X;
}

int HNEPFileCsv::SaveHis(const std::string& path, const BaseData& data) { return SUCCESS_X; }

int HNEPFileCsv::SaveEvent(const std::string& path, const BaseData& data) {
  std::lock_guard<std::mutex> lock(m_mutexEvent);
  auto hnepData = static_cast<const HEEPEventData&>(data);
  m_alarmFileCfg.buffer << hnepData.SeriaNo << "," << hnepData.ID << "," << hnepData.NMAlarmID << ","
                        << hnepData.AlarmTime << "," << hnepData.AlarmLevel << "," << hnepData.AlarmFlag << ","
                        << hnepData.AlarmDesc << "," << hnepData.EventValue << "," << hnepData.SignalNumber << ","
                        << hnepData.AlarmRemark << std::endl;
  m_alarmFileCfg.insertIndex++;
  m_alarmFileCfg.curSize += m_alarmFileCfg.buffer.str().size();
  if (m_alarmFileCfg.curSize >= size_t(m_saveFileCfg.saveSize * 1024)) {
    xbrother::util::MakePath(m_alarmFileCfg.filePath);
    m_alarmFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_alarmFileCfg.fileIndex) + ".csv";
    std::string strPath = m_alarmFileCfg.filePath + "/" + m_alarmFileCfg.curFile;
    //给文件一个标题
    std::ofstream out(strPath, std::ios::app | std::ios::binary);
    if (!xbrother::util::FileExist(strPath)) {
      out << "SeriaNo,"
          << "SignalID,"
          << "NMAlarmID,"
          << "AlarmTime,"
          << "AlarmLevel,"
          << "AlarmFlag,"
          << "AlarmDesc,"
          << "EventValue,"
          << "SignalNumber,"
          << "AlarmRemark" << std::endl;
    }
    out << m_alarmFileCfg.buffer.str();
    m_alarmFileCfg.totalSize += m_alarmFileCfg.buffer.str().size();
    m_alarmFileCfg.buffer.str("");
    // m_alarmFileCfg.buffer.clear();
    m_alarmFileCfg.curSize = 0;
    out.close();

    //文件分割
    if (m_alarmFileCfg.totalSize >= size_t(m_saveFileCfg.splitSize * 1024)) {
      std::string strHistoryPath = m_alarmFileCfg.filePath + "/AlarmIndex.txt";
      std::ofstream outIndex(strHistoryPath);
      outIndex << ++m_alarmFileCfg.fileIndex;
      m_alarmFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_alarmFileCfg.fileIndex) + ".csv";
      m_alarmFileCfg.insertIndex = 0;
      m_alarmFileCfg.totalSize = 0;
      m_alarmFileCfg.buffer.clear();
    }
  }
  return SUCCESS_X;
}

int HNEPFileCsv::Reset(const std::string& path) {
  if (m_saveFileCfg.basePath.empty()) {
    Error("base file path is empty");
    return CONFIG_ERROR;
  }
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);

  m_alarmFileCfg.filePath = m_saveFileCfg.basePath + "/Alarm/" + m_date;
  m_historyFileCfg.filePath = m_saveFileCfg.basePath + "/Measurement/" + m_date;
  m_alarmFileCfg.fileIndex = 0;
  m_historyFileCfg.fileIndex = 0;

  RemoveExpireDir();

  return SUCCESS_X;
}

void HNEPFileCsv::RemoveExpireDir() {
  if (m_saveFileCfg.basePath.empty()) {
    Error("base file path is empty");
    return;
  }
  auto alarmFiles = GetFileNameFromPath(m_saveFileCfg.basePath + "/Alarm");
  for (auto& filename : alarmFiles) {
    if (xbrother::util::IsDateExpire(filename, m_saveFileCfg.expire)) {
      std::string strCmd = "rm -r " + m_saveFileCfg.basePath + "/Alarm/" + filename;
      std::system(strCmd.c_str());
    }
  }

  auto measurementFiles = GetFileNameFromPath(m_saveFileCfg.basePath + "/Measurement");
  for (auto& filename : measurementFiles) {
    if (xbrother::util::IsDateExpire(filename, m_saveFileCfg.expire)) {
      std::string strCmd = "rm -r " + m_saveFileCfg.basePath + "/Measurement/" + filename;
      std::system(strCmd.c_str());
    }
  }
}

std::vector<std::string> HNEPFileCsv::GetFileNameFromPath(const std::string& path) {
  if (path.empty()) {
    Error("base file path is empty");
    return {};
  }

  std::vector<std::string> subDir;
  DIR* dir = opendir(path.c_str());
  if (dir != nullptr) {
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
      if (entry->d_type == DT_DIR) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") {
          continue;
        }
        subDir.push_back(name);
      }
    }
    closedir(dir);
  }
  return subDir;
}

}  // namespace xboard
}  // namespace xbrother