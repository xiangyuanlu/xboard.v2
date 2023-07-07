
#include "ctcc_file_xml.h"

// #include <filesystem>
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

CTCCFileXml::CTCCFileXml() {}
CTCCFileXml::~CTCCFileXml() {}

int CTCCFileXml::SetParam(const std::string& type, const std::string& param) {
  //
  if (type == "GUID") {
    UpdateGUID(param);
  }
  return SUCCESS_X;
}

bool CTCCFileXml::ParseParam(const std::string& path) {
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

int CTCCFileXml::UpdateGUID(const std::string& SUID) {
  //
  m_SUID = SUID;
  auto nodeHistory = m_docHistory.first_node("SUID");
  nodeHistory->first_attribute(nullptr)->value(SUID.c_str());

  auto nodeHis = m_docHis.first_node("SUID");
  nodeHis->first_attribute(nullptr)->value(SUID.c_str());

  return SUCCESS_X;
}

void CTCCFileXml::SaveConf2File(const std::string filePath, const std::string savePath) {
  std::ifstream file(filePath);
  if (!file.is_open()) return;
  nlohmann::json jsCfg;
  file >> jsCfg;
  jsCfg["fileParam"]["path"] = savePath;
  std::cout << "conf:" << jsCfg.dump(4);

  std::ofstream outFile(filePath);
  outFile << jsCfg.dump(4);
}

int CTCCFileXml::Init(const std::string& path, const std::string& SUID) {
  m_SUID = SUID;
  if (!ParseParam(path)) {
    m_basePath = "/xbrother/app/xtemplate/norths/CTCCBNorth/tmpData/Spot";
    m_expire = 7;
    m_saveSize = 256;
    m_splitSize = 1024;
    m_interval = 100;
    Error("bnorths: {}:file config parse error,use default confing", path);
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

  Info("bnorth:Spot Data Save to {}", m_basePath);

  m_HisSaveCount = 0;
  m_HisSplitCount = 0;
  m_HistorySaveCount = 0;
  m_HistorySplitCount = 0;
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_filePath = m_basePath + "/" + m_date;
  xbrother::util::MakePath(m_basePath);

  RemoveExpireDir();

  /*rapidxml::xml_node<>* rot = m_docHistory.allocate_node(
      rapidxml::node_pi, m_docHistory.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  m_docHistory.append_node(rot);
  rapidxml::xml_node<>* supidNode = m_docHistory.allocate_node(rapidxml::node_element, "SUID", nullptr);
  m_deviceListHistory = m_docHistory.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode->append_attribute(m_docHistory.allocate_attribute(nullptr, SUID.c_str()));
  m_docHistory.append_node(supidNode);
  supidNode->append_node(m_deviceListHistory);*/
  m_deviceListHistory = CreateDocTitle(m_docHistory);

  /*rapidxml::xml_node<>* rot1 =
      m_docHis.allocate_node(rapidxml::node_pi, m_docHis.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  m_docHis.append_node(rot1);
  rapidxml::xml_node<>* supidNode1 = m_docHis.allocate_node(rapidxml::node_element, "SUID", nullptr);
  m_deviceListHis = m_docHis.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode1->append_attribute(m_docHis.allocate_attribute(nullptr, SUID.c_str()));
  m_docHis.append_node(supidNode1);
  supidNode1->append_node(m_deviceListHis);*/
  m_deviceListHis = CreateDocTitle(m_docHis);

  //读文件获取
  xbrother::util::MakePath(m_filePath);
  std::string strHistoryPath = m_filePath + "/HistoryIndex.txt";
  std::ifstream historyFile(strHistoryPath);
  if (historyFile.is_open()) {
    std::string line;
    std::getline(historyFile, line);
    m_historyIndex = atoi(line.c_str());
  }
  std::string strHisPath = m_filePath + "/HisIndex.txt";
  std::ifstream hisFile(strHisPath);
  if (hisFile.is_open()) {
    std::string line;
    std::getline(hisFile, line);
    m_hisIndex = atoi(line.c_str());
  }
  m_strHisFile = "HisData" + std::to_string(m_hisIndex) + ".xml";
  m_strHistoryFile = "HistoryData" + std::to_string(m_historyIndex) + ".xml";

  return SUCCESS_X;
}

rapidxml::xml_node<>* CTCCFileXml::CreateDocTitle(rapidxml::xml_document<>& doc) {
  rapidxml::xml_node<>* rot =
      doc.allocate_node(rapidxml::node_pi, doc.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  doc.append_node(rot);
  rapidxml::xml_node<>* supidNode = doc.allocate_node(rapidxml::node_element, "SUID", nullptr);
  rapidxml::xml_node<>* deviceList = doc.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode->append_attribute(doc.allocate_attribute(nullptr, m_SUID.c_str()));
  doc.append_node(supidNode);
  supidNode->append_node(deviceList);
  return deviceList;
}

int CTCCFileXml::SaveHistory(const std::string& path, const BaseData& data) {
  std::lock_guard<std::mutex> lock(m_mutexHistory);
  auto ctccData = static_cast<const TelcomHistoryData&>(data);
  if (!m_deviceListHistory) {
    Error("Init xml file error");
    return UNKNOW_ERROR;
  }
  std::string addDeviceId = data.deviceId;
  std::string addDeviceName = data.deviceName;
  rapidxml::xml_node<char>* deviceNode = nullptr;
  for (auto node = m_deviceListHistory->first_node(); node; node = node->next_sibling()) {
    // std::cout << node->name() << std::endl;
    // std::cout << node->value() << std::endl;
    auto attr = node->first_attribute();
    std::string deviceID = std::string(attr->value());
    attr = attr->next_attribute();
    std::string deviceName = std::string(attr->value());
    if (addDeviceId == deviceID && addDeviceName == deviceName) {
      deviceNode = node;
      break;
    }
  }
  if (!deviceNode) {
    deviceNode = m_docHistory.allocate_node(rapidxml::node_element, "Device", nullptr);
    deviceNode->append_attribute(
        m_docHistory.allocate_attribute("DeviceID", m_docHistory.allocate_string(addDeviceId.c_str())));
    deviceNode->append_attribute(
        m_docHistory.allocate_attribute("DeviceName", m_docHistory.allocate_string(addDeviceName.c_str())));
    m_deviceListHistory->append_node(deviceNode);
  }

  rapidxml::xml_node<>* signal = m_docHistory.allocate_node(rapidxml::node_element, "Signal", nullptr);
  deviceNode->append_node(signal);
  signal->append_attribute(
      m_docHistory.allocate_attribute("SPID", m_docHistory.allocate_string(ctccData.SPID.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MaxVal", m_docHistory.allocate_string(ctccData.maxVal.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MaxValTime", m_docHistory.allocate_string(ctccData.maxTime.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MinVal", m_docHistory.allocate_string(ctccData.minVal.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MinValTime", m_docHistory.allocate_string(ctccData.minTime.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("PeriodStart", m_docHistory.allocate_string(ctccData.periodStart.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("PeriodEnd", m_docHistory.allocate_string(ctccData.periodEnd.c_str())));
  m_HistorySaveCount++;

  // std::string strText;
  // rapidxml::print(std::back_inserter(strText), m_docHistory, 0);
  // if (strText.size() >= size_t(m_saveSize * 1024)) {
  if (m_HistorySaveCount * ONEHISTORYSIZE > m_saveSize * 1024) {
    xbrother::util::MakePath(m_filePath);
    std::string strPath = m_filePath + "/" + m_strHistoryFile;
    std::ofstream out(strPath);
    out << m_docHistory;
    m_HistorySplitCount += m_HistorySaveCount;
    m_HistorySaveCount = 0;

    //文件分割
    if (m_HistorySplitCount * ONEHISTORYSIZE > m_splitSize * 1024) {
      std::string strHistoryPath = m_filePath + "/HistoryIndex.txt";
      std::ofstream outIndex(strHistoryPath);
      outIndex << ++m_historyIndex;
      m_strHistoryFile = "HistoryData" + std::to_string(m_historyIndex) + ".xml";
      m_HistorySplitCount = 0;

      // m_deviceListHistory->remove_all_nodes();
      // m_deviceListHistory->remove_all_attributes();
      m_docHistory.clear();
      m_deviceListHistory = CreateDocTitle(m_docHistory);
    }
  }
  return SUCCESS_X;
}

int CTCCFileXml::SaveHis(const std::string& path, const BaseData& data) {
  std::lock_guard<std::mutex> lock(m_mutexHis);
  auto ctccData = static_cast<const TelcomHisData&>(data);
  std::string addDeviceId = data.deviceId;
  std::string addDeviceName = data.deviceName;
  rapidxml::xml_node<char>* deviceNode = nullptr;
  for (auto node = m_deviceListHis->first_node(); node; node = node->next_sibling()) {
    // std::cout << node->name() << std::endl;
    // std::cout << node->value() << std::endl;
    auto attr = node->first_attribute();
    std::string deviceID = std::string(attr->value());
    attr = attr->next_attribute();
    std::string deviceName = std::string(attr->value());
    if (addDeviceId == deviceID && addDeviceName == deviceName) {
      deviceNode = node;
      break;
    }
  }
  if (!deviceNode) {
    deviceNode = m_docHis.allocate_node(rapidxml::node_element, "Device", nullptr);
    deviceNode->append_attribute(
        m_docHis.allocate_attribute("DeviceID", m_docHis.allocate_string(addDeviceId.c_str())));
    deviceNode->append_attribute(
        m_docHis.allocate_attribute("DeviceName", m_docHis.allocate_string(addDeviceName.c_str())));
    m_deviceListHis->append_node(deviceNode);
  }

  rapidxml::xml_node<>* signal = m_docHis.allocate_node(rapidxml::node_element, "Signal", nullptr);
  deviceNode->append_node(signal);
  signal->append_attribute(m_docHis.allocate_attribute("SPID", m_docHis.allocate_string(ctccData.SPID.c_str())));
  signal->append_attribute(
      m_docHis.allocate_attribute("TtiggerVal", m_docHis.allocate_string(ctccData.triggerVal.c_str())));
  signal->append_attribute(
      m_docHis.allocate_attribute("Meanings", m_docHis.allocate_string(ctccData.meanings.c_str())));
  signal->append_attribute(
      m_docHis.allocate_attribute("RecordTime", m_docHis.allocate_string(ctccData.recordTime.c_str())));
  m_HisSaveCount++;

  // std::string strText;
  // rapidxml::print(std::back_inserter(strText), m_docHis, 0);
  // if (strText.size() >= size_t(m_saveSize * 1024)) {
  if (m_HisSaveCount * ONEHISSIZE >= m_saveSize * 1024) {
    xbrother::util::MakePath(m_filePath);
    std::string strPath = m_filePath + "/" + m_strHisFile;
    std::ofstream out(strPath);
    out << m_docHis;
    m_HisSplitCount += m_HisSaveCount;
    m_HisSaveCount = 0;

    if (m_HisSplitCount * ONEHISSIZE >= m_splitSize * 1024) {
      std::string strHisPath = m_filePath + "/HisIndex.txt";
      std::ofstream outIndex(strHisPath);
      outIndex << ++m_hisIndex;
      m_strHisFile = "HisData" + std::to_string(m_hisIndex) + ".xml";
      m_HisSplitCount = 0;

      // m_deviceListHis->remove_all_nodes();
      // m_deviceListHis->remove_all_attributes();
      m_docHis.clear();
      m_deviceListHis = CreateDocTitle(m_docHis);
    }
  }
  return SUCCESS_X;
}

int CTCCFileXml::Reset(const std::string& path) {
  if (m_basePath.empty()) {
    Error("base file path is empty");
    return CONFIG_ERROR;
  }
  auto strTmpDate = xbrother::util::GetDateFileName();
  m_date = strTmpDate.substr(0, sizeof("yyyymmdd") - 1);
  m_filePath = m_basePath + "/" + m_date;
  m_hisIndex = 0;
  m_historyIndex = 0;
  m_strHisFile = "HisData" + std::to_string(m_hisIndex) + ".xml";
  m_strHistoryFile = "HistoryData" + std::to_string(m_historyIndex) + ".xml";
  std::string strHisPath = m_filePath + "/HisIndex.txt";
  std::ofstream outHisIndex(strHisPath);
  outHisIndex << m_hisIndex;

  std::string strHistoryPath = m_filePath + "/HisIndex.txt";
  std::ofstream outHistoryIndex(strHistoryPath);
  outHistoryIndex << m_historyIndex;

  RemoveExpireDir();

  return SUCCESS_X;
}

void CTCCFileXml::RemoveExpireDir() {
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

std::vector<std::string> CTCCFileXml::GetFileNameFromPath(const std::string& path) {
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