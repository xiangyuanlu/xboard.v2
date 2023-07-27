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
}

bool CTCCResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  return ParseRow(deviceSpots, m_spotCache);
}
}  // namespace xboard
}  // namespace xbrother