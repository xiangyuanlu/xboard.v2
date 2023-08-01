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
  spotData.SPName = rowData[m_ctccIndexer.SPName()];
  spotData.SpNiceName = rowData[m_ctccIndexer.SpNiceName()];
  spotData.SPType = EnumType(atoi(rowData[m_ctccIndexer.SPType()].c_str()));
  spotData.Unit = rowData[m_ctccIndexer.Unit()];
  spotData.SignalType = rowData[m_ctccIndexer.SignalType()];
  spotData.AlarmMeanings = rowData[m_ctccIndexer.AlarmMeanings()];
  spotData.NormalMeanings = rowData[m_ctccIndexer.NormalMeanings()];
  spotData.MapperValue = rowData[m_ctccIndexer.MapperValue()];
  spotData.Operator = rowData[m_ctccIndexer.Operator()];
  spotData.OptionID = atoi(rowData[m_ctccIndexer.OptionID()].c_str());
  spotData.AlarmLevel = EnumAlarmLevel(atoi(rowData[m_ctccIndexer.AlarmLevel()].c_str()));
  spotData.AlarmThreshold = rowData[m_ctccIndexer.AlarmThreshold()];
  spotData.StartDelay = atoi(rowData[m_ctccIndexer.StartDelay()].c_str());
  spotData.EndDelay = atoi(rowData[m_ctccIndexer.EndDelay()].c_str());
  spotData.Period = atoi(rowData[m_ctccIndexer.Period()].c_str());
  spotData.AbsoluteVal = rowData[m_ctccIndexer.AbsoluteVal()];
  spotData.RelativeVal = rowData[m_ctccIndexer.RelativeVal()];
  spotData.Hysteresis = rowData[m_ctccIndexer.Hysteresis()];
}

bool CTCCResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  return ParseRow(deviceSpots, m_spotCache);
}
}  // namespace xboard
}  // namespace xbrother