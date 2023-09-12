#include "CTCC_container.h"

#include "pkg/util/strings/x_split.h"

namespace xbrother {
namespace xboard {

std::string DOValue::GetDOValue(const std::string& inValue) { return inValue; }

FixedDOValue::FixedDOValue(const std::string& fixedValue) : m_value(fixedValue) {}

std::string FixedDOValue::GetDOValue(const std::string& inValue) { return m_value; }

MapperDOValue::MapperDOValue(const std::string& mapperExpr, const std::string& assignOper) {
  util::SplitStringToMap(mapperExpr, ";", assignOper, m_valueMap);
}

std::string MapperDOValue::GetDOValue(const std::string& inValue) {
  auto it = m_valueMap.find(inValue);
  return it == m_valueMap.end() ? inValue : it->second;
}

bool DOContainer::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  m_resourceID = spotNode.resourceID;
  m_SPType = spotNode.spotData.spotMessage.SPType;
  const auto& valueExpr = spotNode.spotData.spotMessage.MapperValue;
  //无状态码
  if (valueExpr.empty()) {
    m_DOValue = std::make_shared<DOValue>();
    return true;
  }
  //使用:作为赋值号映射
  auto pos = valueExpr.find(':');
  if (pos != std::string::npos) {
    m_DOValue = std::make_shared<MapperDOValue>(valueExpr, ":");
    return true;
  }
  //使用=作为赋值号映射
  pos = valueExpr.find('=');
  if (pos != std::string::npos) {
    m_DOValue = std::make_shared<MapperDOValue>(valueExpr, "=");
    return true;
  }
  //使用固定值
  m_DOValue = std::make_shared<FixedDOValue>(valueExpr);
  return true;
}

bool AOContainer::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  m_resourceID = spotNode.resourceID;
  m_SPType = spotNode.spotData.spotMessage.SPType;
  m_currentValue = spotNode.spotData.spotValuePtr->spotValue.value;
  return true;
}

}  // namespace xboard
}  // namespace xbrother