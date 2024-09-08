#include "CTCC_resource_mgr.h"

#include "CTCC_context.h"
#include "pkg/util/log/log.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

CTCCResourceMgr::CTCCResourceMgr() : m_context(nullptr) { m_IDAccessor = std::make_shared<StdIDAccessor>(); }

//涉及告警、存储规则下发，测点值，全局变量，使用CTCCContext初始化
bool CTCCResourceMgr::Init(CTCCContext* context) {
  if (nullptr == context->cfg || nullptr == context->spotCache) return false;
  m_context = context;
  auto indexPath = context->cfg->commonConf.BNorthHome + context->cfg->commonConf.fileConf.indexConfig;
  if (!ResourceMgr::Init(indexPath, context->spotCache)) {
    Error("bnorth: resource index config failed, source file:{}", indexPath);
    return false;
  }
  if (!m_ctccIndexer.Load(m_sourceIndex.indexs)) {
    Error("index error. check north::resourceIndex.json file");
    return false;
  }
  m_resourceContext.RegisterParseNotic("CTCCResource",
                                       std::bind(&CTCCResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("CTCCResource", std::bind(&CTCCResourceMgr::Clear, this));
  return true;
}

//更新测点的模板选型
bool CTCCResourceMgr::SetSpotStdOption(const std::string& thirdDid, const std::string& spid,
                                       EnumConfigOption optionID) {
  auto subSPID = StdOptionHandler::GetSubSPID(spid);
  StdConfigOption stdConfigOption;
  if (!m_stdOptionHandler.GetStdOption(subSPID, optionID, stdConfigOption)) {
    Error("bnorth: Spot {} cannot find subSPID: {} OptionID: {}!", spid, subSPID, optionID);
    return false;
  }
  if (!SetSpot(thirdDid, spid, stdConfigOption)) {
    Error("bnorth: SetSpotStdOption failed, DeviceID: {} not found", thirdDid);
    return false;
  }
  // TODO添加其他回调
  return true;
}

//根据现有资源生成测点配置实例表(TODO:优化生成方式)
// PS:如果是全局的字符串，直接使用即可,不需要使用allocate_string
bool CTCCResourceMgr::CreateCfgInstanceFile(const std::string& path) {
  rapidxml::xml_document xmlDoc;
  auto root = xmlDoc.allocate_node(rapidxml::node_pi, "xml version= '1.0' encoding= 'utf-8'");
  xmlDoc.append_node(root);
  auto supidNode = xmlDoc.allocate_node(rapidxml::node_element, "SU", nullptr);
  supidNode->append_attribute(xmlDoc.allocate_attribute("ID", m_context->cfg->localInfoConf.SUID.c_str()));
  xmlDoc.append_node(supidNode);

  auto deviceListNode = xmlDoc.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode->append_node(deviceListNode);
  {
    std::shared_lock<std::shared_mutex> locker(m_resMtx);
    for (auto& [deviceID, deviceInfo] : m_thirdDid2device) {
      //每个设备
      auto deviceNode = xmlDoc.allocate_node(rapidxml::node_element, "Device", nullptr);

      // deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceID", xmlDoc.allocate_string(deviceID.c_str())));
      deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceID", deviceID.c_str()));
      deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceName", deviceInfo.deviceData.DeviceName.c_str()));
      deviceNode->append_attribute(xmlDoc.allocate_attribute("Description", deviceInfo.deviceData.DeviceName.c_str()));
      deviceNode->append_attribute(xmlDoc.allocate_attribute(
          "DeviceHLType", xmlDoc.allocate_string(to_string(deviceInfo.deviceData.DeviceHLType).c_str())));

      deviceListNode->append_node(deviceNode);

      for (auto& [spid, spotProxy] : deviceInfo.spotProxys) {
        //每个测点
        const auto& spotAttr = spotProxy.spotData.spotMessage;
        auto spNode = xmlDoc.allocate_node(rapidxml::node_element, "Signal", nullptr);
        spNode->append_attribute(xmlDoc.allocate_attribute("SPID", spid.c_str()));
        spNode->append_attribute(
            xmlDoc.allocate_attribute("SPType", xmlDoc.allocate_string(to_string(int(spotAttr.SPType)).c_str())));
        spNode->append_attribute(xmlDoc.allocate_attribute("SPName", spotAttr.SPName.c_str()));
        spNode->append_attribute(xmlDoc.allocate_attribute("AlarmMeanings", spotAttr.AlarmMeanings.c_str()));
        spNode->append_attribute(xmlDoc.allocate_attribute("NormalMeanings", spotAttr.NormalMeanings.c_str()));
        spNode->append_attribute(
            xmlDoc.allocate_attribute("OptionID", xmlDoc.allocate_string(to_string(int(spotAttr.OptionID)).c_str())));
        spNode->append_attribute(xmlDoc.allocate_attribute("Unit", spotAttr.Unit.c_str()));
        spNode->append_attribute(xmlDoc.allocate_attribute("Describe", spotAttr.SpNiceName.c_str()));
        deviceNode->append_node(spNode);
      }
    }
  }
  std::ofstream file(path);
  file << xmlDoc;
  file.close();
  return true;
}

void CTCCResourceMgr::Clear() { ResourceHandler<SpotAttr, DeviceAttr>::Clear(); }

void CTCCResourceMgr::Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) {
  deviceData.DeviceName = rowData[m_ctccIndexer.DeviceName()];
  deviceData.DeviceHLType = atoi(rowData[m_ctccIndexer.DeviceHLType()].c_str());
  deviceData.DeviceType = rowData[m_ctccIndexer.DeviceType()];
}

void CTCCResourceMgr::Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) {
  spotData.SPName = rowData[m_ctccIndexer.SPName()];
  spotData.SpNiceName = rowData[m_ctccIndexer.SpNiceName()];
  spotData.SPType = EnumType(atoi(rowData[m_ctccIndexer.SPType()].c_str()));
  spotData.Unit = rowData[m_ctccIndexer.Unit()];
  spotData.SignalType = rowData[m_ctccIndexer.SignalType()];
  spotData.AlarmMeanings = rowData[m_ctccIndexer.AlarmMeanings()];
  spotData.NormalMeanings = rowData[m_ctccIndexer.NormalMeanings()];
  spotData.MapperValue = rowData[m_ctccIndexer.MapperValue()];
  spotData.Operator = rowData[m_ctccIndexer.Operator()];
  spotData.OptionID = EnumConfigOption(atoi(rowData[m_ctccIndexer.OptionID()].c_str()));
  spotData.AlarmLevel = EnumAlarmLevel(atoi(rowData[m_ctccIndexer.AlarmLevel()].c_str()));
  spotData.AlarmThreshold = rowData[m_ctccIndexer.AlarmThreshold()];
  spotData.StartDelay = atoi(rowData[m_ctccIndexer.StartDelay()].c_str());
  spotData.EndDelay = atoi(rowData[m_ctccIndexer.EndDelay()].c_str());
  spotData.Period = atoi(rowData[m_ctccIndexer.Period()].c_str());
  spotData.AbsoluteVal = rowData[m_ctccIndexer.AbsoluteVal()];
  spotData.RelativeVal = rowData[m_ctccIndexer.RelativeVal()];
  spotData.Hysteresis = rowData[m_ctccIndexer.Hysteresis()];
  if (rowData.size() >= m_ctccIndexer.SO_StartTime()) {
    spotData.SOName = rowData[m_ctccIndexer.SOName()];
    spotData.SO_Manufac = rowData[m_ctccIndexer.SO_Manufac()];
    spotData.SO_Model = rowData[m_ctccIndexer.SO_Model()];
    spotData.SO_OutputCapacity = rowData[m_ctccIndexer.SO_OutputCapacity()];
    spotData.SO_OutputUnit = rowData[m_ctccIndexer.SO_OutputUnit()];
    spotData.SO_StartTime = rowData[m_ctccIndexer.SO_StartTime()];
  }
}

//当设备属性更新时，传入最新数据通知其他模块(TODO:比较更新效率)
void CTCCResourceMgr::OnDeviceUpdated(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& deviceNode) {
  // TODO添加其他回调

  //更新资源表
  std::vector<std::string> rowData(m_sourceIndex.indexSize, "");
  Device2Row(deviceNode.deviceData, rowData);
  //使用部分更新方式
  for (auto& spotIt : deviceNode.spotProxys) {
    m_resourceContext.SetRow(deviceNode.thirdDid, spotIt.first, rowData, false);
  }
}

//当测点属性更新时，传入最新数据通知其他模块
void CTCCResourceMgr::OnSpotUpdated(const std::string& thirdDid, const DeviceAttr& deviceAttr,
                                    const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  // TODO添加其他回调

  //更新资源表
  std::vector<std::string> rowData(m_sourceIndex.indexSize, "");
  //使用替换方式(TODO:比较直接替换和部分更新的效率)
  rowData[m_ctccIndexer.ThirdDid()] = thirdDid;
  rowData[m_ctccIndexer.SPID()] = spotNode.spid;
  rowData[m_ctccIndexer.ResourceID()] = spotNode.resourceID;
  Device2Row(deviceAttr, rowData);
  Spot2Row(spotNode.spotData.spotMessage, rowData);
  m_resourceContext.SetRow(thirdDid, spotNode.spid, rowData);
}

bool CTCCResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  return ParseGroup(deviceSpots, m_spotCache);
}

void CTCCResourceMgr::Device2Row(const DeviceAttr& deviceData, std::vector<std::string>& rowData) {
  rowData[m_ctccIndexer.DeviceName()] = deviceData.DeviceName;
  rowData[m_ctccIndexer.DeviceHLType()] = std::to_string(deviceData.DeviceHLType);
  rowData[m_ctccIndexer.DeviceType()] = deviceData.DeviceType;
}

void CTCCResourceMgr::Spot2Row(const SpotAttr& spotData, std::vector<std::string>& rowData) {
  rowData[m_ctccIndexer.SPName()] = spotData.SPName;
  rowData[m_ctccIndexer.SpNiceName()] = spotData.SpNiceName;
  rowData[m_ctccIndexer.SPType()] = std::to_string(static_cast<int>(spotData.SPType));
  rowData[m_ctccIndexer.Unit()] = spotData.Unit;
  rowData[m_ctccIndexer.SignalType()] = spotData.SignalType;
  rowData[m_ctccIndexer.AlarmMeanings()] = spotData.AlarmMeanings;
  rowData[m_ctccIndexer.NormalMeanings()] = spotData.NormalMeanings;
  rowData[m_ctccIndexer.MapperValue()] = spotData.MapperValue;
  rowData[m_ctccIndexer.Operator()] = spotData.Operator;
  rowData[m_ctccIndexer.OptionID()] = std::to_string(static_cast<int>(spotData.OptionID));
  rowData[m_ctccIndexer.AlarmLevel()] = std::to_string(static_cast<int>(spotData.AlarmLevel));
  rowData[m_ctccIndexer.AlarmThreshold()] = spotData.AlarmThreshold;
  rowData[m_ctccIndexer.StartDelay()] = std::to_string(spotData.StartDelay);
  rowData[m_ctccIndexer.EndDelay()] = std::to_string(spotData.EndDelay);
  rowData[m_ctccIndexer.Period()] = std::to_string(spotData.Period);
  rowData[m_ctccIndexer.AbsoluteVal()] = spotData.AbsoluteVal;
  rowData[m_ctccIndexer.RelativeVal()] = spotData.RelativeVal;
  rowData[m_ctccIndexer.Hysteresis()] = spotData.Hysteresis;
  rowData[m_ctccIndexer.SOName()] = spotData.SOName;
  rowData[m_ctccIndexer.SO_Manufac()] = spotData.SO_Manufac;
  rowData[m_ctccIndexer.SO_Model()] = spotData.SO_Model;
  rowData[m_ctccIndexer.SO_OutputCapacity()] = spotData.SO_OutputCapacity;
  rowData[m_ctccIndexer.SO_OutputUnit()] = spotData.SO_OutputUnit;
  rowData[m_ctccIndexer.SO_StartTime()] = spotData.SO_StartTime;
}

}  // namespace xboard
}  // namespace xbrother