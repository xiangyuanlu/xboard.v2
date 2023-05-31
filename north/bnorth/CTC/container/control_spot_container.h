//遥调,遥控点

#pragma once

#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

//遥控点容器,使用映射值
class DOContainer : public ISpotContainer {
 public:
  bool Load(const SpotProxy<SpotResource>& spotNode);

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline const std::string& GetDOValue() { return m_DOValue; }

 private:
  std::string m_resourceID;  //本地测点resourceID
  std::string m_DOValue;     //实际控制值
};

//遥调点容器,使用实际值
class AOContainer : public ISpotContainer {
 public:
  bool Load(const SpotProxy<SpotResource>& spotNode);

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline const std::string& GetCurrentValue() { return m_currentValue; }

 private:
  std::string m_resourceID;    //本地测点resourceID
  std::string m_currentValue;  //当前值
};

}  // namespace xboard
}  // namespace xbrother