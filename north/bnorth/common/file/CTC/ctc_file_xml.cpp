#pragma once
#include "ctc_file_xml.h"

#include <fstream>
#include <iostream>
#include <string>

#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

CTCFileXml::CTCFileXml() {}
CTCFileXml::~CTCFileXml() {}

int CTCFileXml::Init(std::string path) {
  rapidxml::xml_node<>* rot = m_docHistory.allocate_node(
      rapidxml::node_pi, m_docHistory.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  m_docHistory.append_node(rot);
  rapidxml::xml_node<>* supidNode = m_docHistory.allocate_node(rapidxml::node_element, "SUID", nullptr);
  m_deviceListHistory = m_docHistory.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode->append_attribute(m_docHistory.allocate_attribute(nullptr, "123456"));
  m_docHistory.append_node(supidNode);
  supidNode->append_node(m_deviceListHistory);

  rapidxml::xml_node<>* rot1 =
      m_docHis.allocate_node(rapidxml::node_pi, m_docHis.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  m_docHis.append_node(rot1);
  rapidxml::xml_node<>* supidNode1 = m_docHis.allocate_node(rapidxml::node_element, "SUID", nullptr);
  m_deviceListHis = m_docHis.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode1->append_attribute(m_docHis.allocate_attribute(nullptr, "123456"));
  m_docHis.append_node(supidNode1);
  supidNode1->append_node(m_deviceListHis);

  //读文件获取
  std::string strHistoryPath = path + "/HistoryIndex.txt";
  std::ifstream historyFile(strHistoryPath);
  if (historyFile.is_open()) {
    std::string line;
    std::getline(historyFile, line);
    m_historyIndex = atoi(line.c_str());
  }
  std::string strHisPath = path + "/HisIndex.txt";
  std::ifstream hisFile(strHisPath);
  if (hisFile.is_open()) {
    std::string line;
    std::getline(hisFile, line);
    m_hisIndex = atoi(line.c_str());
  }
  m_strHisFile = "HisData" + std::to_string(m_hisIndex) + ".xml";
  m_strHistoryFile = "HistoryData" + std::to_string(m_historyIndex) + ".xml";

  return 0;
}

int CTCFileXml::SaveHistory(const std::string& path, const BaseData& data) {
  auto ctcData = static_cast<const TelcomHistoryData&>(data);
  if (!m_deviceListHistory) {
    Error("Init xml file error");
    return 0;
  }
  std::string addDeviceId = "11_0";
  std::string addDeviceName = "共济设备0";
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
  signal->append_attribute(m_docHistory.allocate_attribute("SPID", m_docHistory.allocate_string(ctcData.spid.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MaxVal", m_docHistory.allocate_string(ctcData.maxVal.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MaxValTime", m_docHistory.allocate_string(ctcData.maxTime.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MinVal", m_docHistory.allocate_string(ctcData.minVal.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("MinValTime", m_docHistory.allocate_string(ctcData.minTime.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("PeriodStart", m_docHistory.allocate_string(ctcData.periodStart.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("PeriodStart", m_docHistory.allocate_string(ctcData.periodStart.c_str())));
  signal->append_attribute(
      m_docHistory.allocate_attribute("PeriodEnd", m_docHistory.allocate_string(ctcData.periodEnd.c_str())));

  std::string strText;
  rapidxml::print(std::back_inserter(strText), m_docHistory, 0);
  if (strText.size() >= 1024 * 1024) {
    xbrother::util::MakePath(path);
    std::string strPath = path + "/" + m_strHisFile;
    std::ofstream out(strPath);
    out << m_docHistory;

    std::string strHistoryPath = path + "/HistoryIndex.txt";
    std::ofstream outIndex(strHistoryPath);
    outIndex << ++m_historyIndex;
    m_strHistoryFile = "HistoryData" + std::to_string(m_historyIndex) + ".xml";

    m_deviceListHistory->remove_all_nodes();
    m_deviceListHistory->remove_all_attributes();
  }
  return 0;
}

int CTCFileXml::SaveHis(const std::string& path, const BaseData& data) {
  auto ctcData = static_cast<const TelcomHisData&>(data);
  std::string addDeviceId = "11_0";
  std::string addDeviceName = "共济设备0";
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
  signal->append_attribute(m_docHis.allocate_attribute("SPID", m_docHis.allocate_string(ctcData.spid.c_str())));
  signal->append_attribute(
      m_docHis.allocate_attribute("TtiggerVal", m_docHis.allocate_string(ctcData.triggerVal.c_str())));
  signal->append_attribute(m_docHis.allocate_attribute("Meanings", m_docHis.allocate_string(ctcData.meanings.c_str())));
  signal->append_attribute(
      m_docHis.allocate_attribute("RecordTime", m_docHis.allocate_string(ctcData.recordTime.c_str())));

  std::string strText;
  rapidxml::print(std::back_inserter(strText), m_docHis, 0);
  if (strText.size() >= 1024 * 1) {
    if (!xbrother::util::FileExist(path)) xbrother::util::MakePath(path);
    std::string strPath = path + "/" + m_strHisFile;
    std::ofstream out(strPath);
    if (!out.is_open()) {
      return 0;
    }
    out << m_docHis;
    std::string strHisPath = path + "/HisIndex.txt";
    std::ofstream outIndex(strHisPath);
    outIndex << ++m_hisIndex;
    m_strHisFile = "HisData" + std::to_string(m_hisIndex) + ".xml";

    m_deviceListHis->remove_all_nodes();
    m_deviceListHis->remove_all_attributes();
  }
  return 0;
}

int CTCFileXml::Reset() {
  m_hisIndex = 0;
  m_historyIndex = 0;
  std::ofstream outHisIndex("HisIndex.txt");
  outHisIndex << m_hisIndex;

  std::ofstream outHistoryIndex("HistoryIndex.txt");
  outHistoryIndex << m_historyIndex;
  return 0;
}

}  // namespace xboard
}  // namespace xbrother