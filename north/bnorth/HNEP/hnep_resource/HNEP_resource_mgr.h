#pragma once

#include "HNEP_define.h"
#include "HNEP_resource_indexer.h"
#include "resource/resource_handler.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

//合并SPID=SignalID+SignalNumber，其余不变
class HNEPIDAccessor : public IDAccessor {
 public:
  bool LoadIndex(const std::unordered_map<std::string, int>& header2index) override;

  bool LoadRow(const std::vector<std::string>& rowData) override;

 private:
  int m_ResourceIDIndex;
  int m_ThirdDidIndex;
  int m_SignalIDIndex;
  int m_SignalNumberIndex;
};

class HNEPContext;
struct TDevConfList;

//注意只能使用shared_ptr实例化
class HNEPResourceMgr : public ResourceMgr, public ResourceHandler<SpotAttr, DeviceAttr> {
 public:
  HNEPResourceMgr();

  bool Init(HNEPContext* context);

  bool Init(const std::string& indexFilePath, SpotCache* spotCache);

  void Clear();

  void SaveFile();

  void SaveDevConfFile();

 protected:
  void Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) final;

  void Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) final;

  void OnDeviceUpdated(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& deviceNode) final;

  void OnSpotUpdated(const std::string& thirdDid, const DeviceAttr& deviceAttr,
                     const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

 private:
  bool ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
    return ParseGroup(deviceSpots, m_spotCache);
  }

  void OnResourceReplaced(size_t count);

  void SaveDevConfFile(const TDevConfList& tDevConfList);

  void Device2Row(const DeviceAttr& deviceData, std::vector<std::string>& rowData);

  void Spot2Row(const SpotAttr& spotData, std::vector<std::string>& rowData);

 private:
  HNEPResourceIndexer m_hnepIndexer;
  HNEPContext* m_context;
};
}  // namespace xboard
}  // namespace xbrother