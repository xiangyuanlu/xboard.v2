//数据容器，根据需要从resource中提取需要的数据

#pragma once

#include "HNEP_define.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

//只读取ResourceID
class ResourceIDContainer : public ISpotContainer<SpotAttr> {
 public:
  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  inline const std::string& GetResourceID() { return m_resourceID; }

 private:
  std::string m_resourceID;  //本地测点resourceID
};

}  // namespace xboard
}  // namespace xbrother