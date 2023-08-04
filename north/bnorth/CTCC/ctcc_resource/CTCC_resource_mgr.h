#pragma once

#include "CTCC_define.h"
#include "CTCC_resource_indexer.h"
#include "CTCC_stdconfig_option.h"
#include "resource/resource_handler.h"
#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

class CTCCContext;

//注意只能使用shared_ptr实例化
class CTCCResourceMgr : public ResourceMgr, public ResourceHandler<SpotAttr, DeviceAttr> {
 public:
  CTCCResourceMgr();

  bool Init(CTCCContext* context);

  //加载标准模板选型方案表
  bool LoadStdOptionFile(const std::string& path) { return m_stdOptionHandler.LoadFile(path); }

  bool SetSpotStdOption(const std::string& thirdDid, const std::string& spid, EnumConfigOption optionID);

  bool CreateCfgInstanceFile(const std::string& path);

  void Clear();

 protected:
  void Row2TargetDevice(const std::vector<std::string>& rowData, DeviceAttr& deviceData) final;

  void Row2TargetSpot(const std::vector<std::string>& rowData, SpotAttr& spotData) final;

  void OnDeviceUpdated(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& deviceNode) final;

  void OnSpotUpdated(const std::string& thirdDid, const DeviceAttr& deviceAttr,
                     const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

 private:
  bool ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots);

  void Device2Row(const DeviceAttr& deviceData, std::vector<std::string>& rowData);

  void Spot2Row(const SpotAttr& spotData, std::vector<std::string>& rowData);

 private:
  CTCCResourceIndexer m_ctccIndexer;
  StdOptionHandler m_stdOptionHandler;  //标准化模板配置文件
  CTCCContext* m_context;
};
}  // namespace xboard
}  // namespace xbrother