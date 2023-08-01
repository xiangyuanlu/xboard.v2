#pragma once

#include "CTCC_define.h"
#include "CTCC_resource_indexer.h"
#include "resource/resource_handler.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

//注意只能使用shared_ptr实例化
class CTCCResourceMgr : public ResourceMgr, public ResourceHandler<SpotAttr, DeviceAttr> {
 public:
  CTCCResourceMgr();

  bool Init(const std::string& indexFilePath, SpotCache* spotCache);

  void Clear();

 protected:
  void Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) final;

  void Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) final;

 private:
  bool ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots);

 private:
  CTCCResourceIndexer m_ctccIndexer;
};
}  // namespace xboard
}  // namespace xbrother