#include "HNEP_container.h"

namespace xbrother {
namespace xboard {

bool DOContainer::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  m_resourceID = spotNode.resourceID;
  m_DOValue = spotNode.spotData.spotMessage.MapperValue;
  return true;
}

bool AOContainer::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  m_resourceID = spotNode.resourceID;
  m_currentValue = spotNode.spotData.spotValuePtr->spotValue.value;
  return true;
}

}  // namespace xboard
}  // namespace xbrother