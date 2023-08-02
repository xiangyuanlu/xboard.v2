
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
  jsCfg["fileParam"]["path"] = savePath;
  std::cout << "conf:" << jsCfg.dump(4);

  std::ofstream outFile(filePath);
  outFile << jsCfg.dump(4);
}

int HNEPFileCsv::Init(const std::string& path, const std::string& SUID) {
  if (!ParseParam(path)) {
    m_saveFileCfg.basePath = "/xbrother/app/xtemplate/norths/HNEPBNorth/tmpData/Spot";
    m_saveFileCfg.expire = 7;
    m_saveFileCfg.saveSize = 256;
    m_saveFileCfg.splitSize = 1024;
    m_saveFileCfg.interval = 100;
    Error("bnorth: {}:file config parse error,use default confing", path);
  }

  //如果插入TF卡则写到TF卡，没有TF则写入默认路径(硬件是Pro)
  auto TFCardPath = xbrother::util::GetTFCardPath();
  if (!TFCardPath.empty()) {
    std::string strTmp = TFCardPath + "/HNEPBNorth/tmpData/Spot";
    if (strTmp != m_saveFileCfg.basePath) {
      m_saveFileCfg.basePath = strTmp;
      //把TF卡路径写到配置
      SaveConf2File(path, strTmp);
    }
  } else if (m_saveFileCfg.basePath.find("/media/mmcblk") != std::string::npos) {
    std::string strTmp = "/xbrother/app/xtemplate/norths/HNEPBNorth/tmpData/Spot";
    m_saveFileCfg.basePath = strTmp;
    SaveConf2File(path, strTmp);
  }

  Info("bnorth:spot data save to {}", m_saveFileCfg.basePath);

  m_SUID = SUID;
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_alarmFileCfg.filePath = m_saveFileCfg.basePath + "/Alarm/" + m_date;
  m_historyFileCfg.filePath = m_saveFileCfg.basePath + "/Measurement/" + m_date;

  xbrother::util::MakePath(m_alarmFileCfg.filePath);
  std::string strAlarmIndex = m_alarmFileCfg.filePath + "/AlarmIndex.txt";
  std::ifstream AlarmFile(strAlarmIndex);
  if (AlarmFile.is_open()) {
    std::string line;
    std::getline(AlarmFile, line);
    m_alarmFileCfg.fileIndex = atoi(line.c_str());
  }
  std::string strHisPath = m_historyFileCfg.filePath + "/HisIndex.txt";
  std::ifstream hisFile(strHisPath);
  if (hisFile.is_open()) {
    std::string line;
    std::getline(hisFile, line);
    m_historyFileCfg.fileIndex = atoi(line.c_str());
  }
  m_alarmFileCfg.curFile =
      m_historyFileCfg.filePath + "/" + m_SUID + "_Alarm" + std::to_string(m_alarmFileCfg.fileIndex) + ".log";
  m_historyFileCfg.curFile =
      m_historyFileCfg.filePath + "/" + m_SUID + "_HistoryData" + std::to_string(m_alarmFileCfg.fileIndex) + ".csv";
  m_alarmFileCfg.curSize = 0;
  m_historyFileCfg.curSize = 0;
  m_alarmFileCfg.insertIndex = 0;
  m_historyFileCfg.insertIndex = 0;
  // if (xbrother::util::FileExist(m_alarmFileCfg.curFile)) {
  //   struct stat statbuf;
  //   stat(m_alarmFileCfg.curFile.c_str(), &statbuf);
  //   stat(m_alarmFileCfg.curFile.c_str(), &statbuf);
  //   m_alarmFileCfg.curSize = statbuf.st_size;
  // }
  // if (xbrother::util::FileExist(m_historyFileCfg.curFile)) {
  //   struct stat statbuf;
  //   stat(m_historyFileCfg.curFile.c_str(), &statbuf);
  //   m_historyFileCfg.curSize = statbuf.st_size;
  // }

  RemoveExpireDir();

  return SUCCESS_X;
}

int HNEPFileCsv::SaveHistory(const std::string& path, const BaseData& data) {
  auto hnepData = static_cast<const HEEPHistoryData&>(data);
  m_historyFileCfg.buffer << m_historyFileCfg.insertIndex << "," << hnepData.Time << "," << hnepData.deviceId << ","
                          << hnepData.SingalID << "," << hnepData.SingalNumber << "," << hnepData.SignalDesc << ","
                          << hnepData.SignalType << "," << hnepData.Value << std::endl;
  m_historyFileCfg.insertIndex++;
  m_historyFileCfg.curSize += m_historyFileCfg.buffer.str().size();
  if (m_historyFileCfg.curSize >= size_t(m_saveFileCfg.saveSize * 1024)) {
    xbrother::util::MakePath(m_historyFileCfg.filePath);
    m_historyFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_historyFileCfg.fileIndex) + ".csv";
    std::string strPath = m_historyFileCfg.filePath + "/" + m_historyFileCfg.curFile;
    std::ofstream out(strPath, std::ios::app | std::ios::binary);
    out << m_historyFileCfg.buffer.str();
    m_historyFileCfg.curSize += m_historyFileCfg.buffer.str().size();
    m_historyFileCfg.buffer.clear();

    //文件分割
    if (m_historyFileCfg.curSize >= size_t(m_saveFileCfg.splitSize * 1024)) {
      std::string strHistoryPath = m_historyFileCfg.filePath + "/HistoryIndex.txt";
      std::ofstream outIndex(strHistoryPath);
      outIndex << ++m_historyFileCfg.fileIndex;
      m_historyFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_historyFileCfg.fileIndex) + ".csv";
      m_historyFileCfg.insertIndex = 0;
      m_historyFileCfg.curSize = 0;
      m_historyFileCfg.buffer.clear();
    }
  }
  return SUCCESS_X;
}

int HNEPFileCsv::SaveHis(const std::string& path, const BaseData& data) { return SUCCESS_X; }

int HNEPFileCsv::SaveEvent(const std::string& path, const BaseData& data) {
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
    std::ofstream out(strPath, std::ios::app | std::ios::binary);
    out << m_alarmFileCfg.buffer.str();
    m_alarmFileCfg.curSize += m_alarmFileCfg.buffer.str().size();
    m_alarmFileCfg.buffer.clear();

    //文件分割
    if (m_alarmFileCfg.curSize >= size_t(m_saveFileCfg.splitSize * 1024)) {
      std::string strHistoryPath = m_alarmFileCfg.filePath + "/HistoryIndex.txt";
      std::ofstream outIndex(strHistoryPath);
      outIndex << ++m_alarmFileCfg.fileIndex;
      m_alarmFileCfg.curFile = m_SUID + "_alarm" + std::to_string(m_alarmFileCfg.fileIndex) + ".csv";
      m_alarmFileCfg.insertIndex = 0;
      m_alarmFileCfg.curSize = 0;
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
  m_alarmFileCfg.insertIndex = 0;
  m_historyFileCfg.insertIndex = 0;

  RemoveExpireDir();

  return SUCCESS_X;
}

void HNEPFileCsv::RemoveExpireDir() {
  if (m_saveFileCfg.basePath.empty()) {
    Error("base file path is empty");
    return;
  }
  auto fileNames = GetFileNameFromPath(m_saveFileCfg.basePath);
  for (auto& filename : fileNames) {
    if (xbrother::util::IsDateExpire(filename, m_saveFileCfg.expire)) {
      std::string strCmd = "rm -r " + m_saveFileCfg.basePath + "/" + filename;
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