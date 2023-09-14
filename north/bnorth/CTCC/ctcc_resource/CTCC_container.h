//数据容器，根据需要从resource中提取需要的数据

#pragma once

#include "CTCC_define.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {

/****************值容器类型****************/

// DO值
class DOValue {
 public:
  virtual ~DOValue() = default;
  virtual std::string GetDOValue(const std::string& inValue);
};

//使用状态码(固定值)的DO值
class FixedDOValue : public DOValue {
 public:
  FixedDOValue(const std::string& fixedValue);
  std::string GetDOValue(const std::string& inValue) override;

 private:
  std::string m_value;
};

//使用映射值的DO值
class MapperDOValue : public DOValue {
 public:
  MapperDOValue(const std::string& mapperExpr, const std::string& assignOper);
  std::string GetDOValue(const std::string& inValue) override;

 private:
  std::unordered_map<std::string, std::string> m_valueMap;
};

/****************点容器类型****************/

//遥控点容器
class DOContainer : public ISpotContainer<SpotAttr> {
 public:
  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline EnumType GetEnumType() { return m_SPType; }
  inline std::string GetDOValue(const std::string& inValue) { return m_DOValue->GetDOValue(inValue); }

 private:
  std::string m_resourceID;  //本地测点resourceID
  EnumType m_SPType;         //测点的实际类型
  std::shared_ptr<DOValue> m_DOValue;
};

//遥调点容器,使用实际值
class AOContainer : public ISpotContainer<SpotAttr> {
 public:
  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  inline const std::string& GetResourceID() { return m_resourceID; }
  inline EnumType GetEnumType() { return m_SPType; }
  inline const std::string& GetCurrentValue() { return m_currentValue; }

 private:
  std::string m_resourceID;    //本地测点resourceID
  EnumType m_SPType;           //测点的实际类型
  std::string m_currentValue;  //当前值
};

}  // namespace xboard
}  // namespace xbrother