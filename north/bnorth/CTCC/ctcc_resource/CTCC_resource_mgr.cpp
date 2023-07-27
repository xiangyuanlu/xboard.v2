#include "CTCC_resource_mgr.h"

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

void CTCCResourceMgr::Clear() { ResourceHandler<SpotAttr, DeviceAttr>::Clear(); }

void CTCCResourceMgr::Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) {
  deviceData.DeviceName = rowData[m_ctccIndexer.DeviceName()];
  deviceData.DeviceHLType = atoi(rowData[m_ctccIndexer.DeviceHLType()].c_str());
  deviceData.DeviceType = rowData[m_ctccIndexer.DeviceType()];
}

void CTCCResourceMgr::Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) {
  spotData.spName = rowData[m_ctccIndexer.SPName()];
  spotData.spNiceName = rowData[m_ctccIndexer.SpNiceName()];
  spotData.spType = EnumType(atoi(rowData[m_ctccIndexer.SPType()].c_str()));
  spotData.unit = rowData[m_ctccIndexer.Unit()];
  spotData.signalType = rowData[m_ctccIndexer.SignalType()];
  spotData.alarmMeaning = rowData[m_ctccIndexer.AlarmMeaning()];
  spotData.normalMeaning = rowData[m_ctccIndexer.NormalMeaning()];
  spotData.mapperValue = rowData[m_ctccIndexer.MapperValue()];
  spotData.alarmOperator = rowData[m_ctccIndexer.Operator()];
  spotData.optionID = atoi(rowData[m_ctccIndexer.OptionID()].c_str());
  spotData.alarmLevel = EnumAlarmLevel(atoi(rowData[m_ctccIndexer.AlarmLevel()].c_str()));
  spotData.alarmThreshold = rowData[m_ctccIndexer.AlarmThreshold()];
  spotData.startDelay = atoi(rowData[m_ctccIndexer.StartDelay()].c_str());
  spotData.endDelay = atoi(rowData[m_ctccIndexer.EndDelay()].c_str());
  spotData.period = atoi(rowData[m_ctccIndexer.Period()].c_str());
  spotData.absoluteVal = rowData[m_ctccIndexer.AbsoluteVal()];
  spotData.relativeVal = rowData[m_ctccIndexer.RelativeVal()];
  spotData.hysteresis = rowData[m_ctccIndexer.Hysteresis()];
}

bool CTCCResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  return ParseRow(deviceSpots, m_spotCache);
}
}  // namespace xboard
}  // namespace xbrother