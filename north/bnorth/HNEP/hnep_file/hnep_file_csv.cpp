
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

#define ONEHISSIZE 97
#define ONEHISTORYSIZE 194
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
  m_basePath = fileParamCfg["path"].get<std::string>();
  m_interval = fileParamCfg["interval"].get<int>();
  m_saveSize = fileParamCfg["saveSize"].get<int>();
  m_splitSize = fileParamCfg["splitSize"].get<int>();
  m_expire = fileParamCfg["expire"].get<int>();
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
  m_SUID = SUID;
  if (!ParseParam(path)) {
    m_basePath = "/xbrother/app/xtemplate/norths/CTCCBNorth/tmpData/Spot";
    m_expire = 7;
    m_saveSize = 256;
    m_splitSize = 1024;
    m_interval = 100;
    Error("bnorth: {}:file config parse error,use default confing", path);
  }

  //如果插入TF卡则写到TF卡，没有TF则写入默认路径(硬件是Pro)
  auto TFCardPath = xbrother::util::GetTFCardPath();
  if (!TFCardPath.empty()) {
    std::string strTmp = TFCardPath + "/CTCCBNorth/tmpData/Spot";
    if (strTmp != m_basePath) {
      m_basePath = strTmp;
      //把TF卡路径写到配置
      SaveConf2File(path, strTmp);
    }
  } else if (m_basePath.find("/media/mmcblk") != std::string::npos) {
    std::string strTmp = "/xbrother/app/xtemplate/norths/CTCCBNorth/tmpData/Spot";
    m_basePath = strTmp;
    SaveConf2File(path, strTmp);
  }

  Info("bnorth:spot data save to {}", m_basePath);

  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_filePath = m_basePath + "/" + m_date;
  xbrother::util::MakePath(m_basePath);

  RemoveExpireDir();

  return SUCCESS_X;
}

int HNEPFileCsv::SaveHistory(const std::string& path, const BaseData& data) { return SUCCESS_X; }

int HNEPFileCsv::SaveHis(const std::string& path, const BaseData& data) { return SUCCESS_X; }

int HNEPFileCsv::Reset(const std::string& path) {
  if (m_basePath.empty()) {
    Error("base file path is empty");
    return CONFIG_ERROR;
  }
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_filePath = m_basePath + "/" + m_date;

  RemoveExpireDir();

  return SUCCESS_X;
}

void HNEPFileCsv::RemoveExpireDir() {
  if (m_basePath.empty()) {
    Error("base file path is empty");
    return;
  }
  auto fileNames = GetFileNameFromPath(m_basePath);
  for (auto& filename : fileNames) {
    if (xbrother::util::IsDateExpire(filename, m_expire)) {
      std::string strCmd = "rm -r " + m_basePath + "/" + filename;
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