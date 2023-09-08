//数据容器，根据需要从resource中提取需要的数据

#pragma once

#include "CTCC_define.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

//遥控点容器,使用映射值
class DOContainer : public ISpotContainer<SpotAttr> {
 public:
  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline const std::string& GetDOValue() { return m_DOValue; }

 private:
  std::string m_resourceID;  //本地测点resourceID
  std::string m_DOValue;     //实际控制值
};

//遥调点容器,使用实际值
class AOContainer : public ISpotContainer<SpotAttr> {
 public:
  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline const std::string& GetCurrentValue() { return m_currentValue; }

 private:
  std::string m_resourceID;    //本地测点resourceID
  std::string m_currentValue;  //当前值
};

}  // namespace xboard
}  // namespace xbrother