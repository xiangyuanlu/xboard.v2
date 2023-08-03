#include "CTCC_resource_mgr.h"

#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

CTCCResourceMgr::CTCCResourceMgr() { m_IDAccessor = std::make_shared<StdIDAccessor>(); }

bool CTCCResourceMgr::Init(const std::string& indexFilePath, SpotCache* spotCache) {
  if (!ResourceMgr::Init(indexFilePath, spotCache)) return false;
  if (!m_ctccIndexer.Load(m_sourceIndex.indexs)) return false;
  m_resourceContext.RegisterParseNotic("CTCCResource",
                                       std::bind(&CTCCResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("CTCCResource", std::bind(&CTCCResourceMgr::Clear, this));
  return true;
}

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
  rowData[m_ctccIndexer.DeviceName()] == deviceData.DeviceName;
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
}

}  // namespace xboard
}  // namespace xbrother