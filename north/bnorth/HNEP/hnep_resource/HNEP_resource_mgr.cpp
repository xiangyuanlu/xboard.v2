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

//当设备属性更新时，传入最新数据通知其他模块(TODO:比较更新效率)
void HNEPResourceMgr::OnDeviceUpdated(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& deviceNode) {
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
void HNEPResourceMgr::OnSpotUpdated(const std::string& thirdDid, const DeviceAttr& deviceAttr,
                                    const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  // TODO添加其他回调

  //更新资源表
  std::vector<std::string> rowData(m_sourceIndex.indexSize, "");
  //使用替换方式(TODO:比较直接替换和部分更新的效率)
  // rowData[m_hnepIndexer.ThirdDid()] = thirdDid;
  // rowData[m_hnepIndexer.SPID()] = spotNode.spid;
  // rowData[m_hnepIndexer.ResourceID()] = spotNode.resourceID;
  Device2Row(deviceAttr, rowData);
  Spot2Row(spotNode.spotData.spotMessage, rowData);
  m_resourceContext.SetRow(thirdDid, spotNode.spid, rowData);
}

void HNEPResourceMgr::Device2Row(const DeviceAttr& deviceData, std::vector<std::string>& rowData) {
  rowData[m_hnepIndexer.DeviceName()] = deviceData.DeviceName;
  rowData[m_hnepIndexer.DeviceType()] = deviceData.DeviceType;
  rowData[m_hnepIndexer.DeviceSubType()] = deviceData.DeviceSubType;
  rowData[m_hnepIndexer.Model()] = deviceData.Model;
  rowData[m_hnepIndexer.Brand()] = deviceData.Brand;
  rowData[m_hnepIndexer.RatedCapacity()] = deviceData.RatedCapacity;
  rowData[m_hnepIndexer.Version()] = deviceData.Version;
  rowData[m_hnepIndexer.BeginRunTime()] = deviceData.BeginRunTime;
  rowData[m_hnepIndexer.DevDescribe()] = deviceData.DevDescribe;
  rowData[m_hnepIndexer.ConfRemark()] = deviceData.ConfRemark;
}

void HNEPResourceMgr::Spot2Row(const SpotAttr& spotData, std::vector<std::string>& rowData) {
  rowData[m_hnepIndexer.SignalID()] = spotData.SignalID;
  rowData[m_hnepIndexer.SignalNumber()] = spotData.SignalNumber;
  rowData[m_hnepIndexer.SignalName()] = spotData.SignalName;
  rowData[m_hnepIndexer.SPType()] = std::to_string(static_cast<int>(spotData.SPType));
  rowData[m_hnepIndexer.SPTypeName()] = spotData.SPTypeName;
  rowData[m_hnepIndexer.NMAlarmID()] = spotData.NMAlarmID;
  rowData[m_hnepIndexer.MapperValue()] = spotData.MapperValue;
  rowData[m_hnepIndexer.Operator()] = spotData.Operator;
  rowData[m_hnepIndexer.OptionID()] = std::to_string(static_cast<int>(spotData.OptionID));
  rowData[m_hnepIndexer.AlarmLevel()] = std::to_string(static_cast<int>(spotData.AlarmLevel));
  rowData[m_hnepIndexer.AlarmThreshold()] = spotData.AlarmThreshold;
  rowData[m_hnepIndexer.StartDelay()] = std::to_string(spotData.StartDelay);
  rowData[m_hnepIndexer.EndDelay()] = std::to_string(spotData.EndDelay);
  rowData[m_hnepIndexer.Period()] = std::to_string(spotData.Period);
  rowData[m_hnepIndexer.AbsoluteVal()] = spotData.AbsoluteVal;
  rowData[m_hnepIndexer.RelativeVal()] = spotData.RelativeVal;
  rowData[m_hnepIndexer.Hysteresis()] = spotData.Hysteresis;
  rowData[m_hnepIndexer.StorageRefTime()] = spotData.StorageRefTime;
}

}  // namespace xboard
}  // namespace xbrother