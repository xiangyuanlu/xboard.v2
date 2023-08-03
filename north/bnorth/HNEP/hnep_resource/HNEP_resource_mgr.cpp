#include "HNEP_resource_mgr.h"

namespace xbrother {
namespace xboard {

bool HNEPIDAccessor::LoadIndex(const std::unordered_map<std::string, int>& header2index) {
  auto thirdDidIndexIt = header2index.find(IDLabel::THIRD_DID);
  auto resourceIDIndexIt = header2index.find(IDLabel::RESOURCE_ID);
  auto signalIDIndexIt = header2index.find(AttributeLabel::SignalID);
  auto signalNumberIndexIt = header2index.find(AttributeLabel::SignalNumber);
  if (thirdDidIndexIt == header2index.end() || resourceIDIndexIt == header2index.end() ||
      signalIDIndexIt == header2index.end() || signalNumberIndexIt == header2index.end())
    return false;

  m_ResourceIDIndex = resourceIDIndexIt->second;
  m_ThirdDidIndex = thirdDidIndexIt->second;
  m_SignalIDIndex = signalIDIndexIt->second;
  m_SignalNumberIndex = signalNumberIndexIt->second;

  return true;
}

bool HNEPIDAccessor::LoadRow(const std::vector<std::string>& rowData) {
  m_resourceID = rowData[m_ResourceIDIndex];
  m_thirdDid = rowData[m_ThirdDidIndex];
  //使用SignalID空格SignalNumber作为SPID
  m_SPID = rowData[m_SignalIDIndex] + ' ' + rowData[m_SignalNumberIndex];
  return true;
}

HNEPResourceMgr::HNEPResourceMgr() { m_IDAccessor = std::make_shared<HNEPIDAccessor>(); }

bool HNEPResourceMgr::Init(const std::string& indexFilePath, SpotCache* spotCache) {
  if (!ResourceMgr::Init(indexFilePath, spotCache)) return false;
  if (!m_hnepIndexer.Load(m_sourceIndex.indexs)) return false;
  m_resourceContext.RegisterParseNotic("HNEPResource",
                                       std::bind(&HNEPResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("HNEPResource", std::bind(&HNEPResourceMgr::Clear, this));
  return true;
}

void HNEPResourceMgr::Clear() { ResourceHandler<SpotAttr, DeviceAttr>::Clear(); }

void HNEPResourceMgr::Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) {
  deviceData.DeviceName = rowData[m_hnepIndexer.DeviceName()];
  deviceData.DeviceType = rowData[m_hnepIndexer.DeviceType()];
  deviceData.DeviceSubType = rowData[m_hnepIndexer.DeviceSubType()];
  deviceData.Model = rowData[m_hnepIndexer.Model()];
  deviceData.Brand = rowData[m_hnepIndexer.Brand()];
  deviceData.RatedCapacity = atof(rowData[m_hnepIndexer.RatedCapacity()].c_str());
  deviceData.Version = rowData[m_hnepIndexer.Version()];
  deviceData.BeginRunTime = rowData[m_hnepIndexer.BeginRunTime()];
  deviceData.DevDescribe = rowData[m_hnepIndexer.DevDescribe()];
  deviceData.ConfRemark = rowData[m_hnepIndexer.ConfRemark()];
}

void HNEPResourceMgr::Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) {
  spotData.SignalID = rowData[m_hnepIndexer.SignalID()];
  spotData.SignalNumber = atoi(rowData[m_hnepIndexer.SignalNumber()].c_str());
  spotData.SignalName = rowData[m_hnepIndexer.SignalName()];
  spotData.SPType = EnumType(atoi(rowData[m_hnepIndexer.SPType()].c_str()));
  spotData.SPTypeName = rowData[m_hnepIndexer.SPTypeName()];
  spotData.NMAlarmID = rowData[m_hnepIndexer.NMAlarmID()];
  spotData.MapperValue = rowData[m_hnepIndexer.MapperValue()];
  spotData.Operator = rowData[m_hnepIndexer.Operator()];
  spotData.OptionID = atoi(rowData[m_hnepIndexer.OptionID()].c_str());
  spotData.AlarmLevel = EnumLevel(atoi(rowData[m_hnepIndexer.AlarmLevel()].c_str()));
  spotData.AlarmThreshold = rowData[m_hnepIndexer.AlarmThreshold()];
  spotData.StartDelay = atoi(rowData[m_hnepIndexer.StartDelay()].c_str());
  spotData.EndDelay = atoi(rowData[m_hnepIndexer.EndDelay()].c_str());
  spotData.Period = atoi(rowData[m_hnepIndexer.Period()].c_str());
  spotData.AbsoluteVal = rowData[m_hnepIndexer.AbsoluteVal()];
  spotData.RelativeVal = rowData[m_hnepIndexer.RelativeVal()];
  spotData.Hysteresis = rowData[m_hnepIndexer.Hysteresis()];
  spotData.StorageRefTime = rowData[m_hnepIndexer.StorageRefTime()];
}

bool HNEPResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  return ParseGroup(deviceSpots, m_spotCache);
}

}  // namespace xboard
}  // namespace xbrother